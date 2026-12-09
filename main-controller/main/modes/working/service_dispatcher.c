/**
 * @brief Service dispatcher for handling authentication, events, and user preferences over HTTPS.
 * @file service_dispatcher.c
 */

#include "esp_log.h"

#include "state/machine_state.h"
#include "tasks.h"

static const char *TAG = "S3-03 service_dispatcher";

void service_dispatcher_task(void *arg)
{
    service_request_t request;

    ESP_LOGI(TAG, "started, waiting for requests");
    for (;;) {
        xQueueReceive(service_queue, &request, portMAX_DELAY);

        machine_state_t state = machine_state_get().state;
        if (state != MACHINE_IDLE && state != MACHINE_WORKING) {
            ESP_LOGW(TAG, "Ignoring service request while machine is %s", machine_state_name(state));
            continue;
        }
        /* TODO: send the HTTPS request. */
        ESP_LOGI(TAG, "request kind=%d", (int)request.kind);
    }
}
