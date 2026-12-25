#include "module_ble.h"

#include <stdatomic.h>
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

#include "module_control.h"
#include "ble_commands.h"
#include "ble/module_status.h"
#include "sdkconfig.h"

static const char *TAG = "module_ble";
static uint8_t own_addr_type;
static uint16_t status_handle;
static atomic_uint_fast16_t connection = BLE_HS_CONN_HANDLE_NONE;
static atomic_uint subscription;
static uint32_t next_subscription;
static atomic_bool host_running;
static atomic_uint indications_sent;
static atomic_uint indications_confirmed;
static atomic_uint indications_failed;
static atomic_bool awaiting_confirmation;

/* Records the outcome of the indication in flight, once. */
static void indication_finished(bool confirmed)
{
    if (!atomic_exchange(&awaiting_confirmation, false)) return;
    atomic_fetch_add(confirmed ? &indications_confirmed : &indications_failed, 1);
}

static ble_uuid128_t service_uuid = MODULE_CONTROL_SERVICE_UUID;
static const ble_uuid128_t status_uuid = MODULE_CONTROL_STATUS_UUID;
static const ble_uuid128_t command_uuid = MODULE_CONTROL_COMMAND_UUID;

static int command_access(uint16_t conn_handle, uint16_t attr_handle,
                          struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    (void)attr_handle;
    (void)arg;
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR || !module_ble_subscription() ||
        conn_handle != atomic_load(&connection) || ble_att_mtu(conn_handle) < MODULE_CONTROL_MTU)
        return BLE_ATT_ERR_WRITE_NOT_PERMITTED;

    return ble_commands_write(ctxt->om);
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
        atomic_store(&subscription, 0);
        atomic_store(&connection, BLE_HS_CONN_HANDLE_NONE);
        indication_finished(false);
        ESP_LOGI(TAG, "BLE disconnected: %d", event->disconnect.reason);
        advertise();
        break;
    case BLE_GAP_EVENT_SUBSCRIBE:
        if (event->subscribe.attr_handle == status_handle) {
            if (!event->subscribe.cur_indicate) {
                atomic_store(&subscription, 0);
            } else if (!atomic_load(&subscription)) {
                if (++next_subscription == 0) ++next_subscription;
                atomic_store(&subscription, next_subscription);
            }
            ESP_LOGI(TAG, "Status indications %s",
                     event->subscribe.cur_indicate ? "enabled" : "disabled");
        }
        break;
    case BLE_GAP_EVENT_NOTIFY_TX:
        /* Status 0 only means transmitted; BLE_HS_EDONE is the confirmation. */
        if (!event->notify_tx.indication || event->notify_tx.attr_handle != status_handle ||
            event->notify_tx.status == 0) {
            break;
        }
        if (event->notify_tx.status == BLE_HS_EDONE) {
            indication_finished(true);
        } else {
            indication_finished(false);
            ESP_LOGW(TAG, "Status indication not confirmed: %d", event->notify_tx.status);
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
    atomic_store(&subscription, 0);
    atomic_store(&connection, BLE_HS_CONN_HANDLE_NONE);
    indication_finished(false);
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

esp_err_t module_ble_init(void)
{
    const char *allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
    const char *ids[] = {CONFIG_MODULE_DISPENSER_ID, CONFIG_MODULE_ID};
    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        size_t length = strlen(ids[i]);
        if (length == 0 || length > MODULE_ID_MAX_LENGTH || strspn(ids[i], allowed) != length) {
            ESP_LOGE(TAG, "Module and dispenser IDs must contain 1-32 letters, digits, '-' or '_'");
            return ESP_ERR_INVALID_ARG;
        }
    }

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

bool module_ble_is_initialized(void)
{
    // NimBLE's host state cannot be queried before nimble_port_init().
    return atomic_load(&host_running);
}

uint32_t module_ble_subscription(void)
{
    return atomic_load(&subscription);
}

bool module_ble_indicate(uint32_t expected, const char *json, size_t length)
{
    uint16_t conn_handle = atomic_load(&connection);
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE || !expected || expected != module_ble_subscription()) {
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
    /* Set before sending: the confirmation can arrive on the host task first. */
    bool was_awaiting = atomic_exchange(&awaiting_confirmation, true);
    int rc = ble_gatts_indicate_custom(conn_handle, status_handle, data);
    if (rc != 0) {
        atomic_store(&awaiting_confirmation, was_awaiting);
        ESP_LOGW(TAG, "Cannot indicate module status: %d", rc);
        return false;
    }
    atomic_fetch_add(&indications_sent, 1);
    return true;
}

module_ble_delivery_t module_ble_delivery(void)
{
    return (module_ble_delivery_t) {
        .sent = atomic_load(&indications_sent),
        .confirmed = atomic_load(&indications_confirmed),
        .failed = atomic_load(&indications_failed),
        .awaiting = atomic_load(&awaiting_confirmation),
    };
}
