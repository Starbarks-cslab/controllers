#include "service.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"
#include "tunnel/reverse_test_tunnel.h"

static const char *TAG = "service";
static SemaphoreHandle_t request_lock;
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

esp_err_t service_init(void)
{
    if (request_lock != NULL) return ESP_ERR_INVALID_STATE;
    request_lock = xSemaphoreCreateMutex();
    return request_lock ? ESP_OK : ESP_ERR_NO_MEM;
}

static esp_err_t begin_request(void)
{
    if (request_lock == NULL) return ESP_ERR_INVALID_STATE;
    if (xSemaphoreTake(request_lock, portMAX_DELAY) != pdTRUE) return ESP_FAIL;
#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    esp_err_t err = reverse_test_tunnel_start();
    if (err != ESP_OK) {
        BaseType_t given = xSemaphoreGive(request_lock);
        configASSERT(given == pdTRUE);
        return err;
    }
#endif
    return ESP_OK;
}

static void end_request(void)
{
#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    reverse_test_tunnel_wait_closed();
#endif
    BaseType_t given = xSemaphoreGive(request_lock);
    configASSERT(given == pdTRUE);
}

esp_err_t get_machine_snapshot(machine_snapshot_t **snapshot, int *http_status)
{
    if (!snapshot) return ESP_ERR_INVALID_ARG;
    *snapshot = NULL;

    esp_err_t err = begin_request();
    if (err != ESP_OK) return err;
    cJSON *json = NULL;
    err = api_get_device_snapshot(&api_config, &json, http_status);
    end_request();
    if (err != ESP_OK) return err;

    machine_snapshot_t *result = NULL;
    err = machine_snapshot_parse(json, &result);
    if (err != ESP_OK) {
        cJSON_Delete(json);
        return err;
    }
    if (strcmp(result->device.device_id, api_config.device_id) != 0) {
        ESP_LOGE(TAG, "Machine configuration has the wrong device ID");
        machine_snapshot_delete(result);
        return ESP_ERR_INVALID_RESPONSE;
    }
    *snapshot = result;
    return ESP_OK;
}

esp_err_t publish_machine_status(const api_main_status_t *status, int *http_status)
{
    esp_err_t err = begin_request();
    if (err != ESP_OK) return err;
    err = api_post_main_status(&api_config, status, http_status);
    end_request();
    return err;
}