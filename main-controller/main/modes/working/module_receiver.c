/**
 * @brief Module Receiver task for receiving data from the modules over BLE.
 * @file module_receiver.c
 */

#include <inttypes.h>

#include "esp_log.h"

#include "tasks.h"

static const char *TAG = "S3-04 module_receiver";

void module_receiver_task(void *arg)
{
    module_status_t status;

    ESP_LOGI(TAG, "started, waiting for module data");
    for (;;) {
        /* TODO: the BLE indication callback posts to this queue. */
        xQueueReceive(module_queue, &status, portMAX_DELAY);
        ESP_LOGI(TAG, "module=%u weight=%" PRId32 " g stock=%u",
                 status.module_id, status.weight_grams, status.stock);

        /* Hand the status on for publishing; drop it if the queue is full. */
        if (xQueueSend(data_queue, &status, 0) != pdTRUE) {
            ESP_LOGW(TAG, "data queue full, status dropped");
        }
    }
}
