/**
 * @brief Built-In Self-Tests: periodically verifies the peripherals
 */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "ble/ble.h"
#include "service/service.h"
#include "state/machine_state.h"
#include "task_config.h"
#include "tasks.h"
#include "wifi/wifi.h"

static const char *TAG = "S3-06 self_test";
void self_test_task(void *arg)
{
    (void)arg;
    TickType_t last_wake = xTaskGetTickCount();
    bool wifi_fault = false;
    bool ble_fault = false;

    ESP_LOGI(TAG, "started, period %d ms", SELF_TEST_PERIOD_MS);
    for (;;) {

        if (!wifi_is_connected()) {
            if (!wifi_fault) {
                ESP_LOGE(TAG, "Wi-Fi self-test failed");
                esp_err_t err = machine_state_report_failure(WIFI_DISCONNECTED_REASON);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "Cannot report Wi-Fi failure: %s", esp_err_to_name(err));
                } else {
                    wifi_fault = true;
                }
            }
            
            esp_err_t err = wifi_reconnect();
            if (err != ESP_OK && err != ESP_ERR_NOT_FINISHED) {
                ESP_LOGW(TAG, "Cannot reconnect Wi-Fi: %s", esp_err_to_name(err));
            }
        } else if (wifi_fault) {
            esp_err_t err = machine_state_report_recovery(WIFI_DISCONNECTED_REASON);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Cannot report Wi-Fi recovery: %s", esp_err_to_name(err));
            } else {
                wifi_fault = false;
            }
        }

        if (wifi_is_connected()) {
            if (!ble_is_ready()) {
                if (!ble_fault) {
                    ESP_LOGE(TAG, "BLE self-test failed");
                    esp_err_t err = machine_state_report_failure(MACHINE_BLE_FAILURE_REASON);
                    if (err != ESP_OK) {
                        ESP_LOGE(TAG, "Cannot report BLE failure: %s", esp_err_to_name(err));
                    } else {
                        ble_fault = true;
                    }
                }
            } else if (ble_fault) {
                esp_err_t err = machine_state_report_recovery(MACHINE_BLE_FAILURE_REASON);
                if (err != ESP_OK) {
                    ESP_LOGE(TAG, "Cannot report BLE recovery: %s", esp_err_to_name(err));
                } else {
                    ble_fault = false;
                }
            }

            if (machine_state_has_failure(MACHINE_SERVER_ERROR_REASON)) {
                int status = 0;
                esp_err_t err = check_server_health(&status);
                if (err == ESP_OK) {
                    err = machine_state_report_recovery(MACHINE_SERVER_ERROR_REASON);
                    if (err != ESP_OK) {
                        ESP_LOGE(TAG, "Cannot report budget service recovery: %s", esp_err_to_name(err));
                    }
                } else {
                    ESP_LOGW(TAG, "Server health check failed: %s (HTTP %d)", esp_err_to_name(err), status);
                }
            }
        }

        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(SELF_TEST_PERIOD_MS));
    }
}
