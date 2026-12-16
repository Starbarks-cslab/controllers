#include <stdbool.h>
#include <inttypes.h>
#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "sdkconfig.h"
#include "host/ble_att.h"
#include "host/ble_gap.h"
#include "host/ble_gatt.h"
#include "host/ble_hs.h"
#include "nimble/nimble_port.h"
#include "nimble/nimble_port_freertos.h"
#include "services/gap/ble_svc_gap.h"
#include "services/gatt/ble_svc_gatt.h"

#include "ble/module_status.h"
#include "task_config.h"
#include "tasks.h"
#include "time_sync/time_sync.h"
#include "wifi/wifi.h"

static const char *TAG = "module_status";
static uint8_t own_addr_type;
static uint16_t status_handle;
static atomic_uint_fast16_t connection = BLE_HS_CONN_HANDLE_NONE;
static atomic_bool subscribed;

typedef struct {
    uint32_t id;
    unsigned reports;
    const char *fault;
    bool detected;
} operation_t;

static portMUX_TYPE operation_lock = portMUX_INITIALIZER_UNLOCKED;
static operation_t operation;

void module_complete(uint32_t request_id, const char *fault, bool detected)
{
    portENTER_CRITICAL(&operation_lock);
    operation = (operation_t){
        .id = request_id, .reports = 2, .fault = fault, .detected = detected,
    };
    portEXIT_CRITICAL(&operation_lock);
    ESP_LOGI(TAG, "request=%" PRIu32 " result=%s", request_id, fault ? fault : "success");
}

static ble_uuid128_t service_uuid = BLE_UUID128_INIT(
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f,
    0x77, 0x4e, 0xc5, 0x2d, 0x00, 0x00, 0xe1, 0xa5);
static const ble_uuid128_t status_uuid = BLE_UUID128_INIT(
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f,
    0x77, 0x4e, 0xc5, 0x2d, 0x02, 0x00, 0xe1, 0xa5);
static const ble_uuid128_t command_uuid = BLE_UUID128_INIT(
    0x01, 0x50, 0x91, 0x9d, 0x6b, 0x6b, 0x08, 0x8f,
    0x77, 0x4e, 0xc5, 0x2d, 0x01, 0x00, 0xe1, 0xa5);

static int command_access(uint16_t conn_handle, uint16_t attr_handle,
                          struct ble_gatt_access_ctxt *ctxt, void *arg)
{
    static const char prefix[] =
        "{\"command\":\"dispense\",\"dispenserId\":\"" CONFIG_MODULE_DISPENSER_ID
        "\",\"moduleId\":\"" CONFIG_MODULE_ID "\",\"requestId\":";
    if (ctxt->op != BLE_GATT_ACCESS_OP_WRITE_CHR || !atomic_load(&subscribed) ||
        conn_handle != atomic_load(&connection) || ble_att_mtu(conn_handle) < 256)
        return BLE_ATT_ERR_WRITE_NOT_PERMITTED;

    char json[sizeof(prefix) + 10];
    uint16_t length = OS_MBUF_PKTLEN(ctxt->om);
    if (length <= sizeof(prefix) || length > sizeof(json) ||
        ble_hs_mbuf_to_flat(ctxt->om, json, sizeof(json), &length) ||
        memcmp(json, prefix, sizeof(prefix) - 1) || json[length - 1] != '}' ||
        json[sizeof(prefix) - 1] == '0') return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
    uint64_t id = 0;
    for (size_t i = sizeof(prefix) - 1; i + 1 < length; ++i) {
        if (json[i] < '0' || json[i] > '9') return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;
        id = id * 10 + json[i] - '0';
    }
    if (id > UINT32_MAX) return BLE_ATT_ERR_INVALID_ATTR_VALUE_LEN;

    // NimBLE serializes callbacks. Retain recent IDs across reconnects.
    static uint32_t recent[32];
    static size_t next;
    for (size_t i = 0; i < sizeof(recent) / sizeof(recent[0]); ++i)
        if (recent[i] == id) return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    dispense_command_t command = {.request_id = id, .before = sensors_snapshot()};
    if (sensors_fault(command.before)) return BLE_ATT_ERR_WRITE_NOT_PERMITTED;
    portENTER_CRITICAL(&operation_lock);
    bool busy = operation.id != 0;
    if (!busy) operation = (operation_t){.id = id};
    portEXIT_CRITICAL(&operation_lock);
    if (busy) return BLE_ATT_ERR_INSUFFICIENT_RES;
    if (xQueueSend(dispense_queue, &command, 0) != pdTRUE) {
        portENTER_CRITICAL(&operation_lock);
        operation = (operation_t){0};
        portEXIT_CRITICAL(&operation_lock);
        return BLE_ATT_ERR_INSUFFICIENT_RES;
    }
    recent[next++ % (sizeof(recent) / sizeof(recent[0]))] = id;
    return 0;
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
    nimble_port_run();
    nimble_port_freertos_deinit();
}

esp_err_t module_status_init(void)
{
    const char *allowed = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_";
    const char *ids[] = {CONFIG_MODULE_DISPENSER_ID, CONFIG_MODULE_ID};
    for (size_t i = 0; i < sizeof(ids) / sizeof(ids[0]); ++i) {
        size_t length = strlen(ids[i]);
        if (length == 0 || length > 32 || strspn(ids[i], allowed) != length) {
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
        rc = ble_att_set_preferred_mtu(256);
    }
    if (rc != 0) {
        ESP_LOGE(TAG, "Cannot configure module BLE service: %d", rc);
        return ESP_FAIL;
    }
    ble_hs_cfg.reset_cb = on_reset;
    ble_hs_cfg.sync_cb = on_sync;
    nimble_port_freertos_init(host_task);
    return ESP_OK;
}

static void publish_status(void)
{
    uint16_t conn_handle = atomic_load(&connection);
    if (conn_handle == BLE_HS_CONN_HANDLE_NONE || !atomic_load(&subscribed)) {
        return;
    }

    portENTER_CRITICAL(&operation_lock);
    operation_t current = operation;
    portEXIT_CRITICAL(&operation_lock);
    sensor_snapshot_t sample = sensors_snapshot();
    const char *fault = current.id ? current.fault : sensors_fault(sample);
    module_status_t status = {
        .weight_grams = sample.valid && sample.frame.mg > 0 ? sample.frame.mg / 1000.0 : 0,
        .ir_detected = current.reports ? current.detected : sample.valid && sample.frame.blocked,
    };
    strcpy(status.fault, fault ? fault : "none");
    strcpy(status.state, current.reports ? (fault ? "dispenseFailed" : "dispenseSucceeded") :
                         current.id ? "dispensing" : fault ? "fault" : "idle");
    char request[32] = "";
    if (current.id) snprintf(request, sizeof(request), ",\"requestId\":%" PRIu32, current.id);

    strcpy(status.dispenser_id, CONFIG_MODULE_DISPENSER_ID);
    strcpy(status.module_id, CONFIG_MODULE_ID);
    esp_err_t err = time_sync_utc(status.timestamp, sizeof(status.timestamp));
    static esp_err_t last_time_error = ESP_OK;
    if (err != ESP_OK) {
        if (err != ESP_ERR_NOT_FINISHED && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Cannot obtain status UTC: %s", esp_err_to_name(err));
            return;
        }
        if (err != last_time_error) {
            ESP_LOGW(TAG, "Publishing BLE status without UTC: %s", esp_err_to_name(err));
        }
    }
    last_time_error = err;
    char timestamp[sizeof(status.timestamp) + 2];
    if (err == ESP_OK) {
        snprintf(timestamp, sizeof(timestamp), "\"%s\"", status.timestamp);
    } else {
        strcpy(timestamp, "null");
    }

    char payload[MODULE_STATUS_JSON_SIZE];
    int length = snprintf(payload, sizeof(payload),
                          "{\"dispenserId\":\"%s\",\"moduleId\":\"%s\","
                          "\"timestamp\":%s,\"state\":\"%s\","
                          "\"weightGrams\":%.3f,\"irDetected\":%s,\"fault\":\"%s\"%s}",
                          status.dispenser_id, status.module_id, timestamp,
                          status.state, status.weight_grams,
                          status.ir_detected ? "true" : "false", status.fault, request);
    if (length < 0 || (size_t)length >= sizeof(payload)) {
        ESP_LOGE(TAG, "Module status exceeds payload buffer");
        return;
    }
    if (ble_att_mtu(conn_handle) < length + 3) {
        ESP_LOGW(TAG, "BLE MTU too small for %d-byte status; negotiate at least %d",
                 length, length + 3);
        return;
    }
    struct os_mbuf *data = ble_hs_mbuf_from_flat(payload, (uint16_t)length);
    if (data == NULL) {
        ESP_LOGE(TAG, "Cannot allocate BLE status buffer");
        return;
    }
    int rc = ble_gatts_indicate_custom(conn_handle, status_handle, data);
    if (rc != 0) {
        ESP_LOGW(TAG, "Cannot indicate module status: %d", rc);
    } else {
        if (current.reports) {
            portENTER_CRITICAL(&operation_lock);
            if (--operation.reports == 0) operation = (operation_t){0};
            portEXIT_CRITICAL(&operation_lock);
        }
        ESP_LOGI(TAG, "Published status: %s", payload);
    }
}

void module_status_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    const TickType_t retry_period = pdMS_TO_TICKS(MODULE_WIFI_RETRY_PERIOD_MS);
    TickType_t last_wifi_attempt = last_wake - retry_period;
    for (;;) {
        if (wifi_station_is_started() && !wifi_is_connected()) {
            TickType_t now = xTaskGetTickCount();
            if ((TickType_t)(now - last_wifi_attempt) >= retry_period) {
                esp_err_t err = wifi_reconnect();
                if (err != ESP_ERR_NOT_FINISHED) {
                    last_wifi_attempt = now;
                    if (err != ESP_OK) {
                        ESP_LOGW(TAG, "Cannot reconnect Wi-Fi: %s", esp_err_to_name(err));
                    }
                }
            }
        }
        publish_status();
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(MODULE_STATUS_PERIOD_MS));
    }
}
