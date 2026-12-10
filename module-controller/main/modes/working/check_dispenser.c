/* C3-03 Check Dispenser: verifies with the IR sensor that the capsule was
 * dispensed. */

#include <inttypes.h>

#include "esp_log.h"

#include "tasks.h"

static const char *TAG = "C3-03 check_dispenser";

void check_dispenser_task(void *arg)
{
    dispense_command_t command;

    ESP_LOGI(TAG, "started, waiting for dispenses to verify");
    for (;;) {
        xQueueReceive(check_queue, &command, portMAX_DELAY);
        /* TODO: read the IR sensor and report the result. */
        ESP_LOGI(TAG, "verify request=%" PRIu32, command.request_id);
    }
}
