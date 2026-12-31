/**
 * @brief Module Receiver task for receiving data from the modules over BLE.
 * @file module_receiver.c
 */

#include <stdio.h>
#include <string.h>

#include "esp_log.h"

#include "ble/ble.h"
#include "service/service.h"
#include "state/machine_identity.h"
#include "tasks.h"
#include "time_sync/time_sync.h"

static const char *TAG = "S3-04 module_receiver";

/* Statuses arrive every second; log one only when it differs from the last logged
 * one, or as a sign of life every LOG_REPEAT_COUNT statuses. */
#define LOG_REPEAT_COUNT 30

static void log_status(const module_status_t *status)
{
    static char last[600];
    static int repeats;
    static char line[600]; /* static: keeps the task stack small */
    snprintf(line, sizeof(line), "%s: %.1f g, %s, IR %s, fault %s",
             status->module_id, status->weight_grams, status->state,
             status->ir_detected ? "blocked" : "clear", status->fault);
    if (strcmp(line, last) == 0 && ++repeats < LOG_REPEAT_COUNT) {
        return;
    }
    if (strcmp(line, last) == 0) {
        ESP_LOGI(TAG, "%s (unchanged, %d statuses)", line, repeats);
    } else {
        ESP_LOGI(TAG, "%s", line);
        strcpy(last, line);
    }
    repeats = 0;
}

void module_receiver_task(void *arg)
{
    (void)arg;
    ble_module_message_t message;

    ESP_LOGI(TAG, "started, waiting for module data");
    for (;;) {
        xQueueReceive(module_queue, &message, portMAX_DELAY);
        ESP_LOGD(TAG, "Received BLE module status: %.*s", (int)message.length, message.json);
        module_status_t status;
        esp_err_t err = module_status_parse(message.json, message.length, &status);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Invalid BLE module status: %s", esp_err_to_name(err));
            continue;
        }
        if (strcmp(status.dispenser_id, service_device_id()) != 0) {
            ESP_LOGW(TAG, "Ignoring module %s belonging to dispenser %s",
                     status.module_id, status.dispenser_id);
            continue;
        }
        if (!ble_accept_status(&message, &status)) {
            ESP_LOGW(TAG, "Ignoring stale or unmatched BLE status for %s", status.module_id);
            continue;
        }
        err = machine_identity_observe_module(status.module_id, status.weight_grams);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot record BLE confirmation for module %s: %s", status.module_id, esp_err_to_name(err));
        }
        log_status(&status);

        if (status.timestamp[0] == '\0') {
            err = time_sync_utc(status.timestamp, sizeof(status.timestamp));
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "Untimed BLE status received; cannot forward without main UTC: %s", esp_err_to_name(err));
                continue;
            }
        }

        /* Hand the status on for publishing; drop it if the queue is full. */
        if (xQueueSend(data_queue, &status, 0) != pdTRUE) {
            ESP_LOGW(TAG, "data queue full, status dropped");
        }
    }
}
