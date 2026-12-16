/* BLE GATT peripheral of the module controller. The main controller (central)
 * connects, subscribes to status indications and writes commands. */

#include <stdatomic.h>
#include <string.h>

#include "freertos/FreeRTOS.h"

#include "esp_log.h"
#include "host/ble_att.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "communication/communication.h"

static const char *TAG = "comm_ble";

static const ble_uuid128_t service_uuid = BLE_UUID128_INIT(COMM_BLE_SERVICE_UUID);
static const ble_uuid128_t status_uuid = BLE_UUID128_INIT(COMM_BLE_STATUS_UUID);
static const ble_uuid128_t command_uuid = BLE_UUID128_INIT(COMM_BLE_COMMAND_UUID);

static uint8_t own_addr_type;
static uint16_t status_handle;
static atomic_uint_fast16_t connection = BLE_HS_CONN_HANDLE_NONE;
static atomic_bool subscribed;
static comm_command_cb_t command_callback;

/* Last status, returned on reads. */
static portMUX_TYPE status_lock = portMUX_INITIALIZER_UNLOCKED;
static char last_status[COMM_STATUS_MAX_LEN];
static size_t last_status_length;

static int status_access(uint16_t conn_handle, uint16_t attr_handle,
                         struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_handle;
    (void)attr_handle;
    (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_READ_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    char copy[COMM_STATUS_MAX_LEN];
    portENTER_CRITICAL(&status_lock);
    size_t length = last_status_length;
    memcpy(copy, last_status, length);
    portEXIT_CRITICAL(&status_lock);
    return os_mbuf_append(ctxt->om, copy, length) == 0 ? 0 : BLE_ATT_ERR_INSUFFICIENT_RES;
}

static int command_access(uint16_t conn_handle, uint16_t attr_handle,
                          struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)conn_handle;
    (void)attr_handle;
    (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    comm_command_t command = {.source = COMM_SOURCE_BLE};
    uint16_t length = OS_MBUF_PKTLEN(ctxt->om);
    if (length == 0 || length > COMM_COMMAND_MAX_LEN) {
        ESP_LOGW(TAG, "Rejected %u-byte command", (unsigned)length);
        return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    }
    if (ble_hs_mbuf_to_flat(ctxt->om, command.data, COMM_COMMAND_MAX_LEN, &length) != 0) {
        return BLE_ATT_ERR_UNLIKELY;
    }
    command.data[length] = '\0';
    command.length = length;
    ESP_LOGI(TAG, "Command received: %s", command.data);
    if (command_callback != NULL) {
        command_callback(&command);
    }
    return 0;
}

static const struct ble_gatt_svc_def services[] = {
    {
        .type = BLE_GATT_SVC_TYPE_PRIMARY,
        .uuid = &service_uuid.u,
        .characteristics = (const struct ble_gatt_chr_def[]) {
            {
                .uuid = &status_uuid.u,
                .access_cb = status_access,
                .flags = BLE_GATT_CHR_F_READ | BLE_GATT_CHR_F_INDICATE,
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
    /* The 128-bit service UUID fills most of the advertisement, so the name
     * goes in the scan response. */
    const struct ble_hs_adv_fields fields = {
        .flags = BLE_HS_ADV_F_DISC_GEN | BLE_HS_ADV_F_BREDR_UNSUP,
        .uuids128 = &service_uuid,
        .num_uuids128 = 1,
        .uuids128_is_complete = 1,
    };
    const char *name = ble_svc_gap_device_name();
    const struct ble_hs_adv_fields response = {
        .name = (const uint8_t *)name,
        .name_len = (uint8_t)strlen(name),
        .name_is_complete = 1,
    };
    int rc = ble_gap_adv_set_fields(&fields);
    if (rc == 0) {
        rc = ble_gap_adv_rsp_set_fields(&response);
    }
    if (rc == 0) {
        const struct ble_gap_adv_params params = {
            .conn_mode = BLE_GAP_CONN_MODE_UND,
            .disc_mode = BLE_GAP_DISC_MODE_GEN,
        };
        rc = ble_gap_adv_start(own_addr_type, NULL, BLE_HS_FOREVER, &params, gap_event, NULL);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot advertise: %d", rc);
    } else {
        ESP_LOGI(TAG, "Advertising as \"%s\"", name);
    }
}

static int gap_event(struct ble_gap_event *event, void *arg)
{
    (void)arg;
    switch (event->type) {
    case BLE_GAP_EVENT_CONNECT:
        if (event->connect.status == 0) {
            atomic_store(&connection, event->connect.conn_handle);
            ESP_LOGI(TAG, "Main controller connected");
        } else {
            ESP_LOGW(TAG, "Connection failed: %d", event->connect.status);
            advertise();
        }
        break;
    case BLE_GAP_EVENT_DISCONNECT:
        atomic_store(&subscribed, false);
        atomic_store(&connection, BLE_HS_CONN_HANDLE_NONE);
        ESP_LOGW(TAG, "Disconnected: %d", event->disconnect.reason);
        advertise();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == status_handle) {
            atomic_store(&subscribed, event->subscribe.cur_indicate != 0);
            ESP_LOGI(TAG, "Status indications %s",
                     event->subscribe.cur_indicate ? "enabled" : "disabled");
        }
        break;
    case BLE_GAP_EVENT_MTU:
        ESP_LOGI(TAG, "MTU %u", event->mtu.value);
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
        ESP_LOGE(TAG, "Cannot determine address type: %d", rc);
        return;
    }
    advertise();
}

static void host_task(void *arg)
{
    (void)arg;
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t comm_ble_init(comm_command_cb_t on_command)
{
    esp_err_t err = nimble_port_init();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot initialize NimBLE: %s", esp_err_to_name(err));
        return err;
    }
    command_callback = on_command;

    ble_svc_gap_init();
    ble_svc_gatt_init();
    int rc = ble_svc_gap_device_name_set(COMM_BLE_DEVICE_NAME);
    if (rc == 0) {
        rc = ble_gatts_count_cfg(services);
    }
    if (rc == 0) {
        rc = ble_gatts_add_svcs(services);
    }
    if (rc == 0) {
        rc = ble_att_set_preferred_mtu(COMM_BLE_PREFERRED_MTU);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot configure GATT services: %d", rc);
        return ESP_FAIL;
    }

    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}

bool comm_ble_is_connected(void)
{
    return atomic_load(&connection) != BLE_HS_CONN_HANDLE_NONE;
}

bool comm_ble_is_subscribed(void)
{
    return comm_ble_is_connected() && atomic_load(&subscribed);
}

esp_err_t comm_ble_send_status(const char *json, size_t length)
{
    if (json == NULL || length == 0 || length > COMM_STATUS_MAX_LEN) {
        return ESP_ERR_INVALID_ARG;
    }
    portENTER_CRITICAL(&status_lock);
    memcpy(last_status, json, length);
    last_status_length = length;
    portEXIT_CRITICAL(&status_lock);

    uint16_t conn_handle = atomic_load(&connection);
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE || !atomic_load(&subscribed)) {
        return ESP_ERR_INVALID_STATE;
    }
    /* An indication carries at most MTU - 3 bytes. */
    if (ble_att_mtu(conn_handle) < length + 3) {
        ESP_LOGW(TAG, "MTU %u too small for %u-byte status",
                 ble_att_mtu(conn_handle), (unsigned)length);
        return ESP_ERR_INVALID_SIZE;
    }
    struct os_mbuf *data = ble_hs_mbuf_from_flat(json, (uint16_t)length);
    if (data == NULL) {
        return ESP_ERR_NO_MEM;
    }
    int rc = ble_gatts_indicate_custom(conn_handle, status_handle, data);
    if (rc != 0) {
        ESP_LOGW(TAG, "Cannot indicate status: %d", rc);
        return ESP_FAIL;
    }
    return ESP_OK;
}
