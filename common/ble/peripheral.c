#include "ble/peripheral.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "host/ble_att.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "ble/module_control.h"

static const char *TAG = "ble_peripheral";
static uint8_t own_addr_type;
static uint16_t status_handle;
static atomic_uint_fast16_t connection = BLE_HS_CONN_HANDLE_NONE;
static atomic_bool subscribed;
static atomic_bool host_running;
static ble_dispense_cb_t dispense;
static char command_prefix[sizeof(MODULE_CONTROL_DISPENSE_PREFIX("", "")) +
                           2 * MODULE_CONTROL_ID_MAX_LEN];
static size_t prefix_length;

static ble_uuid128_t service_uuid = MODULE_CONTROL_SERVICE_UUID;
static const ble_uuid128_t status_uuid = MODULE_CONTROL_STATUS_UUID;
static const ble_uuid128_t command_uuid = MODULE_CONTROL_COMMAND_UUID;

static int command_access(uint16_t conn_handle, uint16_t attr_handle,
                          struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attr_handle;
    (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR || !atomic_load(&subscribed) ||
        conn_handle != atomic_load(&connection) || ble_att_mtu(conn_handle) < MODULE_CONTROL_MTU)
        return BLE_ATT_ERR_WRITE_NOT_PERMITTED;

    char json[sizeof(command_prefix) + 10];
    uint16_t length = OS_MBUF_PKTLEN(ctxt->om);
    if (length < prefix_length + 2 || length > prefix_length + 11 ||
        ble_hs_mbuf_to_flat(ctxt->om, json, sizeof(json), &length) ||
        memcmp(json, command_prefix, prefix_length) || json[length - 1] != '}' ||
        json[prefix_length] == '0') return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint64_t id = 0;
    for (size_t i = prefix_length; i + 1 < length; ++i) {
        if (json[i] < '0' || json[i] > '9') return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        id = id * 10 + json[i] - '0';
    }
    if (id > UINT32_MAX) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // NimBLE serializes callbacks. Retain recent IDs across reconnects.
    static uint32_t recent[32];
    static size_t next;
    for (size_t i = 0; i < sizeof(recent) / sizeof(recent[0]); ++i)
        if (recent[i] == id) return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    switch (dispense((uint32_t)id)) {
    case BLE_DISPENSE_ACCEPTED:
        recent[next++ % (sizeof(recent) / sizeof(recent[0]))] = (uint32_t)id;
        return 0;
    case BLE_DISPENSE_REJECTED:
        return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    case BLE_DISPENSE_BUSY:
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    return BLE_ATT_ERR_UNLIKELY;
}

static int status_access(uint16_t conn_handle, uint16_t attr_handle,
                         struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_handle;
    (void)attr_handle;
    (void)ctxt;
    (void)arg;
    return BLE_ATT_ERR_READ_NOT_PERMITTED;
}

static const struct ble_gatt_svc_def services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &service_uuid.u,
        .characteristics = (const struct ble_gatt_chr_def[]) {
            {
                .uuid = &status_uuid.u,
                .access_cb = status_access,
                .flags = BLE_GATT_CHR_F_INDICATE,
                .val_handle = &status_handle,
            },
            {
                .uuid = &command_uuid.u,
                .access_cb = command_access,
                .flags = BLE_GATT_CHR_F_WRITE,
            },
            {0},
        },
    },
    {0},
};

static int gap_event(struct ble_gap_event *event, void *arg);

static void advertise(void)
{
    struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128 = &service_uuid,
        .num_uuids128 = 1,
        .uuids128_is_complete = 1,
    };
    int rc = ble_gap_adv_set_fields(&fields);
    if (rc == 0) {
        const struct ble_gap_adv_params params = {
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
        };
        rc = ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER,
                               &params, gap_event, NULL);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot advertise ModuleControl service: %d", rc);
    }
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            atomic_store(&connection, event->connect.conn_handle);
            ESP_LOGI(TAG, "BLE central connected");
        } else {
            ESP_LOGW(TAG, "BLE connection failed: %d", event->connect.status);
            advertise();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        atomic_store(&subscribed, false);
        atomic_store(&connection, BLE_HS_CONN_HANDLE_NONE);
        ESP_LOGI(TAG, "BLE disconnected: %d", event->disconnect.reason);
        advertise();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == status_handle) {
            atomic_store(&subscribed, event->subscribe.cur_indicate != 0);
            ESP_LOGI(TAG, "Status indications %s",
                     event->subscribe.cur_indicate ? "enabled" : "disabled");
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_TX:
        if (event->notify_tx.indication && event->notify_tx.status != 0 &&
            event->notify_tx.status != BLE_HS_EDONE) {
            ESP_LOGW(TAG, "Status indication failed: %d", event->notify_tx.status);
        }
        break;
    case BLE_GAP_EVENT_ADV_COMPLETE:
        advertise();
        break;
    default:
        break;
    }
    return 0;
}

static void on_reset(int reason)
{
    atomic_store(&subscribed, false);
    atomic_store(&connection, BLE_HS_CONN_HANDLE_NONE);
    ESP_LOGE(TAG, "BLE host reset: %d", reason);
}

static void on_sync(void)
{
    int rc = ble_hs_id_infer_auto(0, &own_addr_type);
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot determine BLE address type: %d", rc);
        return;
    }
    advertise();
}

static void host_task(void *arg)
{
    (void)arg;
    atomic_store(&host_running, true);
    nimble_port_run();
    atomic_store(&host_running, false);
    nimble_port_freertos_deinit();
}

esp_err_t ble_peripheral_init(const char *dispenser_id, const char *module_id,
                             ble_dispense_cb_t on_dispense)
{
    if (dispenser_id == NULL || module_id == NULL || on_dispense == NULL) {
        ESP_LOGE(TAG, "BLE peripheral requires dispenser and module IDs and a dispense callback");
        return ESP_ERR_INVALID_ARG;
    }
    const char *allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
    const char *ids[] = {dispenser_id, module_id};
    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        size_t length = strlen(ids[i]);
        if (length == 0 || length > MODULE_CONTROL_ID_MAX_LEN || strspn(ids[i], allowed) != length) {
            ESP_LOGE(TAG, "Module and dispenser IDs must contain 1-32 letters, digits, '-' or '_'");
            return ESP_ERR_INVALID_ARG;
        }
    }
    int length = snprintf(command_prefix, sizeof(command_prefix),
                          MODULE_CONTROL_DISPENSE_PREFIX("%s", "%s"), dispenser_id, module_id);
    if (length < 0 || (size_t)length >= sizeof(command_prefix)) {
        ESP_LOGE(TAG, "Cannot format BLE command prefix");
        return ESP_ERR_INVALID_SIZE;
    }
    prefix_length = (size_t)length;
    dispense = on_dispense;

    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot initialize NimBLE: %s", esp_err_to_name(err));
        return err;
    }
    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc = ble_gatts_count_cfg(services);
    if (rc == 0) {
        rc = ble_gatts_add_svcs(services);
    }
    if (rc == 0) {
        rc = ble_att_set_preferred_mtu(MODULE_CONTROL_MTU);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot configure module BLE service: %d", rc);
        ESP_ERROR_CHECK_WITHOUT_ABORT(nimble_port_deinit());
        return ESP_FAIL;
    }
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}

bool ble_peripheral_is_initialized(void)
{
    // NimBLE's host state cannot be queried before nimble_port_init().
    return atomic_load(&host_running);
}

bool ble_peripheral_is_subscribed(void)
{
    return atomic_load(&subscribed) && atomic_load(&connection) != BLE_HS_CONN_HANDLE_NONE;
}

bool ble_peripheral_indicate_status(const char *json, size_t length)
{
    uint16_t conn_handle = atomic_load(&connection);
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE || !atomic_load(&subscribed)) {
        return false;
    }
    uint16_t mtu = ble_att_mtu(conn_handle);
    if (mtu < 3 || length > (size_t)(mtu - 3)) {
        ESP_LOGW(TAG, "BLE MTU %u too small for %zu-byte status", (unsigned)mtu, length);
        return false;
    }
    struct os_mbuf *data = ble_hs_mbuf_from_flat(json, (uint16_t)length);
    if (data == NULL) {
        ESP_LOGE(TAG, "Cannot allocate BLE status buffer");
        return false;
    }
    int rc = ble_gatts_indicate_custom(conn_handle, status_handle, data);
    if (rc != 0) {
        ESP_LOGW(TAG, "Cannot indicate module status: %d", rc);
        return false;
    }
    return true;
}
