#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "sdkconfig.h"

#include "ble/module_status.h"
#include "ble/peripheral.h"
#include "module_mqtt.h"
#include "task_config.h"
#include "tasks.h"
#include "time_sync/time_sync.h"
#include "wifi/wifi.h"

static const char *TAG = "module_status";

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

static ble_dispense_response_t request_dispense(uint32_t request_id)
{
    if (measure_fault(measure_snapshot())) return BLE_DISPENSE_REJECTED;
    portENTER_CRITICAL(&operation_lock);
    bool busy = operation.id != 0;
    if (!busy) operation = (operation_t){.id = request_id};
    portEXIT_CRITICAL(&operation_lock);
    if (busy) return BLE_DISPENSE_BUSY;
    if (!dispenser_submit(request_id)) {
        portENTER_CRITICAL(&operation_lock);
        operation = (operation_t){0};
        portEXIT_CRITICAL(&operation_lock);
        return BLE_DISPENSE_BUSY;
    }
    return BLE_DISPENSE_ACCEPTED;
}

esp_err_t module_status_init(void)
{
    return ble_peripheral_init(CONFIG_MODULE_DISPENSER_ID, CONFIG_MODULE_ID, request_dispense);
}

static bool indicate_status(const module_status_t *status)
{
    char timestamp[sizeof(status->timestamp) + 2] = "null";
    if (status->timestamp[0] != '\0') {
        snprintf(timestamp, sizeof(timestamp), "\"%s\"", status->timestamp);
    }
    char request[32] = "";
    if (status->request_id) {
        snprintf(request, sizeof(request), ",\"requestId\":%" PRIu32, status->request_id);
    }
    char payload[MODULE_STATUS_JSON_SIZE];
    int length = snprintf(payload, sizeof(payload),
                          "{\"dispenserId\":\"%s\",\"moduleId\":\"%s\","
                          "\"timestamp\":%s,\"state\":\"%s\","
                          "\"weightGrams\":%.3f,\"irDetected\":%s,\"fault\":\"%s\"%s}",
                          status->dispenser_id, status->module_id, timestamp,
                          status->state, status->weight_grams,
                          status->ir_detected ? "true" : "false", status->fault, request);
    if (length < 0 || (size_t)length >= sizeof(payload)) {
        ESP_LOGE(TAG, "Module status exceeds payload buffer");
        return false;
    }
    if (!ble_peripheral_indicate_status(payload, (size_t)length)) {
        return false;
    }
    ESP_LOGI(TAG, "Published status: %s", payload);
    return true;
}

static void publish_status(void)
{
    bool ble_ready = ble_peripheral_is_subscribed();
    bool mqtt_enabled = module_mqtt_is_enabled();
    if (!ble_ready && !mqtt_enabled) return;

    portENTER_CRITICAL(&operation_lock);
    operation_t current = operation;
    portEXIT_CRITICAL(&operation_lock);
    sensor_snapshot_t sample = measure_snapshot();
    const char *fault = current.id ? current.fault : measure_fault(sample);
    module_status_t status = {
        .dispenser_id = CONFIG_MODULE_DISPENSER_ID,
        .module_id = CONFIG_MODULE_ID,
        .weight_grams = sample.valid && sample.mg > 0 ? sample.mg / 1000.0 : 0,
        .ir_detected = current.reports ? current.detected : sample.blocked,
        .request_id = current.id,
    };
    strcpy(status.fault, fault ? fault : "none");
    strcpy(status.state, current.reports ? (fault ? "dispenseFailed" : "dispenseSucceeded") :
                         current.id ? "dispensing" : fault ? "fault" : "idle");

    esp_err_t err = time_sync_utc(status.timestamp, sizeof(status.timestamp));
    static esp_err_t last_time_error = ESP_OK;
    if (err != ESP_OK) {
        if (err != ESP_ERR_NOT_FINISHED && err != ESP_ERR_INVALID_STATE) {
            ESP_LOGE(TAG, "Cannot obtain status UTC: %s", esp_err_to_name(err));
            return;
        }
        if (err != last_time_error) {
            ESP_LOGW(TAG, "Status UTC unavailable (BLE can continue; MQTT requires UTC): %s",
                     esp_err_to_name(err));
        }
    }
    last_time_error = err;

    if (ble_ready && indicate_status(&status) && current.reports) {
        portENTER_CRITICAL(&operation_lock);
        if (--operation.reports == 0) operation = (operation_t){0};
        portEXIT_CRITICAL(&operation_lock);
    }
    if (mqtt_enabled && err == ESP_OK && wifi_is_connected()) {
        module_mqtt_queue_status(&status);
    }
}

void module_status_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    for (;;) {
        publish_status();
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(MODULE_STATUS_PERIOD_MS));
    }
}
