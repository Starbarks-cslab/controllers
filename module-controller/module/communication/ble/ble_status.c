#include "ble_status.h"

#include <inttypes.h>
#include <stdio.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "module_ble.h"
#include "task_config.h"

static const char *TAG = "ble_status";
typedef struct {
    module_status_t status;
    uint32_t subscription;
} ble_report_t;

static QueueHandle_t status_queue;

static void indicate_status(const module_status_t *status, uint32_t subscription)
{
    char timestamp[sizeof(status->timestamp) + 2] = "null";
    if (status->timestamp[0] != '\0') {
        snprintf(timestamp, sizeof(timestamp), "\"%s\"", status->timestamp);
    }
    char request[32] = "";
    if (status->request_id) {
        snprintf(request, sizeof(request), ",\"requestId\":%" PRIu32, status->request_id);
    }
    char payload[MODULE_STATUS_JSON_SIZE];
    int length = snprintf(payload, sizeof(payload),
                          "{\"dispenserId\":\"%s\",\"moduleId\":\"%s\","
                          "\"timestamp\":%s,\"state\":\"%s\","
                          "\"weightGrams\":%.3f,\"irDetected\":%s,\"fault\":\"%s\"%s}",
                          status->dispenser_id, status->module_id, timestamp,
                          status->state, status->weight_grams,
                          status->ir_detected ? "true" : "false", status->fault, request);
    if (length < 0 || (size_t)length >= sizeof(payload)) {
        ESP_LOGE(TAG, "Module status exceeds payload buffer");
        return;
    }
    module_ble_delivery_t delivery = module_ble_delivery();
    if (delivery.awaiting) {
        ESP_LOGW(TAG, "Previous status still unconfirmed (%" PRIu32 " sent, %" PRIu32
                      " confirmed, %" PRIu32 " failed)",
                 delivery.sent, delivery.confirmed, delivery.failed);
    }
    if (module_ble_indicate(subscription, payload, (size_t)length)) {
        ESP_LOGI(TAG, "Sent status: %s", payload);
    }
}

static void ble_status_task(void *arg)
{
    (void)arg;
    ble_report_t report;
    for (;;) {
        if (xQueueReceive(status_queue, &report, portMAX_DELAY) == pdTRUE) {
            indicate_status(&report.status, report.subscription);
        }
    }
}

esp_err_t ble_status_start(void)
{
    status_queue = xQueueCreate(1, sizeof(ble_report_t));
    if (!status_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(ble_status_task, "ble_status", BLE_STATUS_STACK, NULL,
                    BLE_STATUS_PRIORITY, NULL) != pdPASS) {
        vQueueDelete(status_queue);
        status_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void ble_status_queue(const module_status_t *status, uint32_t subscription)
{
    ble_report_t report = {.status = *status, .subscription = subscription};
    xQueueOverwrite(status_queue, &report);
}
