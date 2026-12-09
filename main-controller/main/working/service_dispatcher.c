/**
 * @brief Service dispatcher for handling authentication, events, and user preferences over HTTPS.
 * @file service_dispatcher.c
 */

#include "esp_log.h"

#include "tasks.h"

static const char *TAG = "S3-03 service_dispatcher";

void service_dispatcher_task(void *arg)
{
    service_request_t request;

    ESP_LOGI(TAG, "started, waiting for requests");
    for (;;) {
        xQueueReceive(service_queue, &request, portMAX_DELAY);

        /* TODO: send the HTTPS request. */
        ESP_LOGI(TAG, "request kind=%d", (int)request.kind);
    }
}
