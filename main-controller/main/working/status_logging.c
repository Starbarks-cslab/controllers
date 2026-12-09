/**
 * @brief Status and Logging task for updating the serial console, LEDs and LCD.
 * @file status_logging.c
 */    

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "task_config.h"
#include "tasks.h"

static const char *TAG = "S3-05 status_logging";

void status_logging_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", STATUS_LOGGING_PERIOD_MS);
    for (;;) {
        /* TODO: refresh the LEDs and the LCD. */
        ESP_LOGI(TAG, "status update");
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(STATUS_LOGGING_PERIOD_MS));
    }
}
