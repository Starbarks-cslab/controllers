#include "machine_identity.h"

#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "sdkconfig.h"

#include "machine_state.h"
#include "service/service.h"
#include "task_config.h"
#include "tunnel/reverse_test_tunnel.h"
#include "wifi/wifi.h"

static const char *TAG = "machine_identity";
static SemaphoreHandle_t identity_lock;
static SemaphoreHandle_t identity_ready;
static machine_snapshot_t *current;

static const api_client_config_t api_config = {
#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    .base_url = "http://127.0.0.1:18081",
#else
    .base_url = CONFIG_MACHINE_API_BASE_URL,
#endif
    .device_id = "demo-dispenser",
    .device_key = "demo-device-key-32-chars-0123456789",
    .server_cert_pem = NULL,
#ifdef CONFIG_MACHINE_ALLOW_INSECURE_HTTP
    .allow_insecure_http_for_development = true,
#endif
};

esp_err_t machine_identity_init(void)
{
    if (identity_lock != NULL) 
        return ESP_ERR_INVALID_STATE;
    
    identity_lock = xSemaphoreCreateMutex();
    if (identity_lock == NULL) 
        return ESP_ERR_NO_MEM;
    
    identity_ready = xSemaphoreCreateBinary();
    if (identity_ready == NULL) {
        vSemaphoreDelete(identity_lock);
        identity_lock = NULL;
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void machine_identity_wait_ready(void)
{
    BaseType_t taken = xSemaphoreTake(identity_ready, portMAX_DELAY);
    configASSERT(taken == pdTRUE);
}

const machine_snapshot_t* machine_identity_acquire(void)
{
    configASSERT(identity_lock != NULL);
    BaseType_t taken = xSemaphoreTake(identity_lock, portMAX_DELAY);
    configASSERT(taken == pdTRUE);
    return current;
}

void machine_identity_release(void)
{
    BaseType_t given = xSemaphoreGive(identity_lock);
    configASSERT(given == pdTRUE);
}

static esp_err_t refresh_identity(int *status)
{
#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    esp_err_t err = reverse_test_tunnel_start();
    if (err != ESP_OK) return err;
#endif

    machine_snapshot_t *snapshot = NULL;

#ifndef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    esp_err_t err;
#endif

    err = get_machine_snapshot(&snapshot, status, &api_config);

#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    reverse_test_tunnel_wait_closed();
#endif

    if (err != ESP_OK) 
        return err;

    machine_identity_acquire();
    machine_snapshot_t *old = current;
    current = snapshot;
    machine_identity_release();
    machine_snapshot_delete(old);

    ESP_LOGI(TAG, "Updated configuration for %s with %u expected modules", api_config.device_id, (unsigned)snapshot->module_count);
    return ESP_OK;
}

void machine_identity_task(void *arg)
{
    (void)arg;
    bool ready = false;
    for (;;) {
        while (!wifi_is_connected()) {
            vTaskDelay(pdMS_TO_TICKS(1000));
        }

        int status = 0;
        esp_err_t err = refresh_identity(&status);
        
        if (err != ESP_OK) {

            ESP_LOGE(TAG, "Identity refresh failed: %s (HTTP %d)", esp_err_to_name(err), status);
            ESP_ERROR_CHECK(machine_state_report_failure(MACHINE_IDENTITY_FAILURE_REASON));
            vTaskDelay(pdMS_TO_TICKS(IDENTITY_RETRY_PERIOD_MS));
            continue;
        }

        ESP_ERROR_CHECK(machine_state_report_recovery(MACHINE_IDENTITY_FAILURE_REASON));
        if (!ready) {
            BaseType_t given = xSemaphoreGive(identity_ready);
            configASSERT(given == pdTRUE);
            ready = true;
        }
        vTaskDelay(pdMS_TO_TICKS(IDENTITY_REFRESH_PERIOD_MS));
    }
}
