/* C3-01 Sensors: reads the load cell periodically. */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "task_config.h"
#include "tasks.h"

static const char *TAG = "C3-01 sensors";

void sensors_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", SENSORS_PERIOD_MS);
    for (;;) {
        /* TODO: read the load cell through the HX711. */
        ESP_LOGI(TAG, "sensor read");
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SENSORS_PERIOD_MS));
    }
}
