/**
 * @brief Built-In Self-Tests: periodically verifies the peripherals
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "task_config.h"
#include "tasks.h"

static const char *TAG = "S3-06 self_test";

void self_test_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", SELF_TEST_PERIOD_MS);
    for (;;) {
        /* TODO: check every peripheral. */
        ESP_LOGI(TAG, "self-test run");
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SELF_TEST_PERIOD_MS));
    }
}
