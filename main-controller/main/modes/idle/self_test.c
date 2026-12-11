/**
 * @brief Built-In Self-Tests: periodically verifies the peripherals
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include <string.h>

#include "esp_log.h"

#include "ble/ble.h"
#include "state/machine_state.h"
#include "task_config.h"
#include "tasks.h"
#include "wifi/wifi.h"

static const char *TAG = "S3-06 self_test";
static const char *BLE_SCAN_FAILED_REASON = "BLE scan unavailable";

void self_test_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", SELF_TEST_PERIOD_MS);
    for (;;) {

        machine_state_snapshot_t snapshot = machine_state_get();
        if (!wifi_is_connected()) {

            if (snapshot.state != MACHINE_OUT_OF_SERVICE) {
                ESP_LOGE(TAG, "Wi-Fi self-test failed");
                esp_err_t err = machine_state_report_failure(WIFI_DISCONNECTED_REASON);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "Cannot report Wi-Fi failure: %s", esp_err_to_name(err));
                }
            }
            
            esp_err_t err = wifi_reconnect();
            if (err != ESP_OK && err != ESP_ERR_NOT_FINISHED) {
                ESP_LOGW(TAG, "Cannot reconnect Wi-Fi: %s", esp_err_to_name(err));
            }
        } else if (snapshot.state == MACHINE_OUT_OF_SERVICE && strcmp(snapshot.reason, WIFI_DISCONNECTED_REASON) == 0) {

            esp_err_t err = machine_state_report_recovery(WIFI_DISCONNECTED_REASON);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Cannot report Wi-Fi recovery: %s", esp_err_to_name(err));
            }
        }

        if (wifi_is_connected()) {
            snapshot = machine_state_get();
            if (!ble_is_ready()) {
                if (snapshot.state != MACHINE_OUT_OF_SERVICE) {
                    ESP_LOGE(TAG, "BLE self-test failed");
                    esp_err_t err = machine_state_report_failure(BLE_SCAN_FAILED_REASON);
                    if (err != ESP_OK) {
                        ESP_LOGE(TAG, "Cannot report BLE failure: %s", esp_err_to_name(err));
                    }
                }
            } else if (snapshot.state == MACHINE_OUT_OF_SERVICE &&
                       strcmp(snapshot.reason, BLE_SCAN_FAILED_REASON) == 0) {
                esp_err_t err = machine_state_report_recovery(BLE_SCAN_FAILED_REASON);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "Cannot report BLE recovery: %s", esp_err_to_name(err));
                }
            }
        }

        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SELF_TEST_PERIOD_MS));
    }
}
