/* C3-02 Dispenser: physically dispenses a capsule with the servo motor. */

#include <inttypes.h>

#include "esp_log.h"

#include "tasks.h"

static const char *TAG = "C3-02 dispenser";

void dispenser_task(void *arg)
{
    dispense_command_t command;

    ESP_LOGI(TAG, "started, waiting for dispense commands");
    for (;;) {
        /* TODO: the BLE write callback posts to this queue. */
        xQueueReceive(dispense_queue, &command, portMAX_DELAY);
        /* TODO: move the servo. */
        ESP_LOGI(TAG, "dispense request=%" PRIu32, command.request_id);

        /* Ask C3-03 to verify that the capsule came out. */
        if (xQueueSend(check_queue, &command, 0) != pdTRUE) {
            ESP_LOGW(TAG, "check queue full, request=%" PRIu32 " not verified",
                     command.request_id);
        }
    }
}
