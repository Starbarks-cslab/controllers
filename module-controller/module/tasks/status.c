#include <string.h>

#include "esp_log.h"
#include "sdkconfig.h"
#include "communication/ble/ble_status.h"
#include "communication/ble/module_ble.h"
#include "communication/mqtt/mqtt_peripherals.h"
#include "communication/mqtt/mqtt_status.h"
#include "operation.h"
#include "task_config.h"
#include "tasks.h"
#include "time_sync/time_sync.h"

static const char *TAG = "module_status";

static void publish_status(void)
{
    uint32_t subscription = module_ble_subscription();
    bool mqtt_ready = mqtt_status_ready();
    // Consume a completed operation once per tick, even when both links are down.
    operation_t current = operation_take_status();
    if (mqtt_ready) mqtt_peripherals_report(measure_snapshot().valid);
    if (!subscription && !mqtt_ready) return;

    sensor_snapshot_t sample = measure_snapshot();
    const char *fault = current.id ? current.fault : measure_fault(sample);
    module_status_t status = {
        .dispenser_id = CONFIG_MODULE_DISPENSER_ID,
        .module_id = CONFIG_MODULE_ID,
        .weight_grams = sample.valid && sample.mg > 0 ? sample.mg / 1000.0 : 0,
        .ir_detected = current.complete ? current.detected : sample.blocked,
        .request_id = current.id,
    };
    strcpy(status.fault, fault ? fault : "none");
    strcpy(status.state, current.complete ? (fault ? "dispenseFailed" : "dispenseSucceeded") :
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
    if (subscription) ble_status_queue(&status, subscription);
    if (mqtt_ready && err == ESP_OK) mqtt_status_queue(&status);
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
