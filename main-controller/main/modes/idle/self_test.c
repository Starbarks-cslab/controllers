/**
 * @brief Built-In Self-Tests: periodically verifies the peripherals
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "state/machine_state.h"
#include "task_config.h"
#include "tasks.h"
#include "wifi/wifi.h"

static const char *TAG = "S3-06 self_test";

void self_test_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", SELF_TEST_PERIOD_MS);
    for (;;) {

        machine_state_t state = machine_state_get().state;

        // TODO: Recover from out-of-service state if possible

        // Test wifi
        if (!wifi_is_connected() && state != MACHINE_OUT_OF_SERVICE) {
            ESP_LOGE(TAG, "Wi-Fi self-test failed");
            esp_err_t err = machine_state_report_failure("Wi-Fi disconnected");
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Cannot report Wi-Fi failure: %s", esp_err_to_name(err));
            }
        }
        
        /* TODO: check the remaining peripherals. */
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SELF_TEST_PERIOD_MS));
    }
}
