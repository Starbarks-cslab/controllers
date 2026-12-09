#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "service/service.h"
#include "service/time_sync.h"
#include "state/machine_state.h"
#include "task_config.h"
#include "tasks.h"
#include "wifi/wifi.h"

static const char *TAG = "status_publishing";

static void publish_status(void)
{
    if (!wifi_is_connected()) {
        ESP_LOGW(TAG, "Cannot publish status while Wi-Fi is disconnected");
        return;
    }

    char timestamp[21];
    esp_err_t err = time_sync_utc(timestamp, sizeof(timestamp));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot obtain synchronized UTC time: %s", esp_err_to_name(err));
        return;
    }

    machine_state_snapshot_t snapshot = machine_state_get();
    const char *fault = "none";
    if (snapshot.state == MACHINE_OUT_OF_SERVICE) {
        fault = snapshot.reason[0] ? snapshot.reason : "out of service";
    } else if (snapshot.state == MACHINE_BOOTING || snapshot.state == MACHINE_MAINTENANCE) {
        fault = machine_state_name(snapshot.state);
    }

    const api_main_status_t status = {
        .timestamp = timestamp,
        .connection = "primary",
        .fault = fault,
    };

    int http_status = 0;
    err = publish_machine_status(&status, &http_status);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot publish machine status: %s (HTTP %d)", esp_err_to_name(err), http_status);
    }
}

void status_publishing_task(void *arg)
{
    (void)arg;
    ESP_LOGI(TAG, "started, period %d ms", STATUS_PUBLISH_PERIOD_MS);
    for (;;) {
        publish_status();
        vTaskDelay(pdMS_TO_TICKS(STATUS_PUBLISH_PERIOD_MS));
    }
}
