/**
 * @brief Dispatches module data and periodically reports machine status.
 * @file data_dispatcher.c
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"

#include "service/service.h"
#include "task_config.h"
#include "tasks.h"

static const char *TAG = "S3-02 data_dispatcher";

void data_dispatcher_task(void *arg)
{
    (void)arg;
    module_status_t status;
    const TickType_t period = pdMS_TO_TICKS(MACHINE_STATUS_REPORT_PERIOD_MS);
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, status period %d ms", MACHINE_STATUS_REPORT_PERIOD_MS);
    report_machine_status();
    for (;;) {
        TickType_t elapsed = xTaskGetTickCount() - last_wake;
        if (elapsed >= period) {
            last_wake += period;
            report_machine_status();
        } else if (xQueueReceive(data_queue, &status, period - elapsed) == pdTRUE) {
            report_module_status(&status);
        }
    }
}
