/**
 * @brief User Input task for handling NFC card reader, rotary encoder, OK and CANCEL buttons.
 * @file user_input.c
 */    

#include <inttypes.h>

#include "esp_log.h"

#include "tasks.h"

static const char *TAG = "S3-01 user_input";

void user_input_task(void *arg)
{
    input_event_t event;

    ESP_LOGI(TAG, "started, waiting for input");
    for (;;) {
        /* TODO: the GPIO interrupts and the NFC reader post to this queue. */
        xQueueReceive(user_input_queue, &event, portMAX_DELAY);
        ESP_LOGI(TAG, "input kind=%d value=%" PRId32, (int)event.kind, event.value);
    }
}
