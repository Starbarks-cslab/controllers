/**
 * @brief Data Dispatcher task for publishing sensor data over MQTT.
 * @file data_dispatcher.c
 */

#include <inttypes.h>
#include "esp_log.h"

#include "tasks.h"

static const char *TAG = "S3-02 data_dispatcher";

void data_dispatcher_task(void *arg)
{
    (void)arg;
    module_status_t status;
    ESP_LOGI(TAG, "started, waiting for data to publish");
    for (;;) {
        if (xQueueReceive(data_queue, &status, portMAX_DELAY) == pdTRUE) {
            /* TODO: publish over MQTT. */
            ESP_LOGI(TAG, "publish module=%u weight=%" PRId32 " g stock=%u",
                     status.module_id, status.weight_grams, status.stock);
        }
    }
}
