#include "service.h"

#include <string.h>
#include <stdlib.h>
#include <inttypes.h>
#include <stdio.h>

#include "esp_log.h"
#include "esp_random.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "sdkconfig.h"
#include "tunnel/reverse_test_tunnel.h"
#include "mqtt/mqtt.h"
#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "time_sync/time_sync.h"
#include "wifi/wifi.h"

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
    if (request_lock == NULL) return ESP_ERR_NO_MEM;
#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    esp_err_t err = reverse_test_tunnel_init();
    if (err != ESP_OK) {
        vSemaphoreDelete(request_lock);
        request_lock = NULL;
        return err;
    }
#endif
    return ESP_OK;
}

const char *service_device_id(void)
{
    return api_config.device_id;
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
    cJSON *flavors = NULL;
    err = begin_request();
    if (err == ESP_OK) {
        err = api_get_flavors(&api_config, &flavors, http_status);
        end_request();
    }
    if (err == ESP_OK) err = machine_snapshot_set_flavors(result, flavors);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot load capsule names: %s", esp_err_to_name(err));
        cJSON_Delete(flavors);
        machine_snapshot_delete(result);
        return err;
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

void report_machine_status(void)
{
    if (!wifi_is_connected()) {
        ESP_LOGW(TAG, "Cannot report machine status while Wi-Fi is disconnected");
        return;
    }
    char timestamp[21];
    esp_err_t err = time_sync_utc(timestamp, sizeof(timestamp));
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot obtain synchronized UTC time: %s", esp_err_to_name(err));
        return;
    }
    machine_state_snapshot_t snapshot = machine_state_get();
    const char *fault = "none";
    if (snapshot.state == MACHINE_OUT_OF_SERVICE) {
        fault = snapshot.reason[0] ? snapshot.reason : "out of service";
    } else if (snapshot.state == MACHINE_BOOTING || snapshot.state == MACHINE_MAINTENANCE) {
        fault = machine_state_name(snapshot.state);
    }
    const api_main_status_t status = {
        .timestamp = timestamp,
        .connection = "primary",
        .fault = fault,
    };
    err = mqtt_publish_main_status(service_device_id(), status.timestamp, status.connection, status.fault);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot publish main status over MQTT: %s", esp_err_to_name(err));
    }
    int http_status = 0;
    err = publish_machine_status(&status, &http_status);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot report machine status: %s (HTTP %d)",
                 esp_err_to_name(err), http_status);
    }
}

void report_module_status(const module_status_t *status)
{
    const machine_snapshot_t *snapshot = machine_identity_acquire();
    if (snapshot == NULL) {
        machine_identity_release();
        ESP_LOGW(TAG, "Module %s status not published before login", status->module_id);
        return;
    }
    char *flavor_id = NULL;
    bool found = false;
    for (size_t i = 0; i < snapshot->module_count; ++i) {
        const machine_module_t *module = &snapshot->modules[i];
        if (strcmp(module->module_id, status->module_id) == 0) {
            found = true;
            flavor_id = strdup(module->flavor_id);
            break;
        }
    }
    machine_identity_release();
    if (flavor_id == NULL) {
        if (found) {
            ESP_LOGE(TAG, "Cannot allocate module flavor");
        } else {
            ESP_LOGW(TAG, "No registered flavor for module %s; status not published",
                     status->module_id);
        }
        return;
    }
    esp_err_t err = mqtt_publish_module_status(status, flavor_id);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot publish module %s over MQTT: %s",
                 status->module_id, esp_err_to_name(err));
    }
    int http_status = 0;
    if (wifi_is_connected()) {
        err = begin_request();
        if (err == ESP_OK) {
            err = api_post_module_status(&api_config, status, flavor_id, &http_status);
            end_request();
        }
    } else {
        err = ESP_ERR_INVALID_STATE;
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot publish module %s over REST: %s (HTTP %d)",
                 status->module_id, esp_err_to_name(err), http_status);
    }
    free(flavor_id);
}

esp_err_t report_dispense_success(const char *module_id, const char *flavor_id, const char *card_identifier)
{
    if (!module_id || !*module_id || !flavor_id || !*flavor_id ||
        !user_auth_valid_card_identifier(card_identifier)) {
        ESP_LOGE(TAG, "Invalid dispense details");
        return ESP_ERR_INVALID_ARG;
    }
    char timestamp[21];
    esp_err_t err = time_sync_utc(timestamp, sizeof(timestamp));
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot timestamp dispense: %s", esp_err_to_name(err));
        return err;
    }
    char event_id[33];
    snprintf(event_id, sizeof(event_id), "%08" PRIx32 "%08" PRIx32 "%08" PRIx32 "%08" PRIx32,
             esp_random(), esp_random(), esp_random(), esp_random());
    cJSON *event = cJSON_CreateObject();
    if (!event) return ESP_ERR_NO_MEM;
    bool valid = cJSON_AddStringToObject(event, "eventId", event_id) &&
                 cJSON_AddStringToObject(event, "dispenserId", service_device_id()) &&
                 cJSON_AddStringToObject(event, "moduleId", module_id) &&
                 cJSON_AddStringToObject(event, "timestamp", timestamp) &&
                 cJSON_AddStringToObject(event, "kind", "dispenseSucceeded") &&
                 cJSON_AddStringToObject(event, "cardIdentifier", card_identifier) &&
                 cJSON_AddStringToObject(event, "flavorId", flavor_id) &&
                 cJSON_AddNumberToObject(event, "quantity", 1);
    char *json = valid ? cJSON_PrintUnformatted(event) : NULL;
    cJSON_Delete(event);
    if (!json) return ESP_ERR_NO_MEM;

    ESP_LOGI(TAG, "Reporting dispense event %s for module %s", event_id, module_id);
    esp_err_t mqtt_err = mqtt_publish_operation_event(service_device_id(), json);
    int status = 0;
    esp_err_t http_err = begin_request();
    if (http_err == ESP_OK) {
        http_err = api_post_operation_event(&api_config, json, &status);
        end_request();
    }
    cJSON_free(json);
    if (mqtt_err != ESP_OK) {
        ESP_LOGE(TAG, "Event %s MQTT queue failed: %s", event_id, esp_err_to_name(mqtt_err));
    }
    if (http_err != ESP_OK) {
        ESP_LOGE(TAG, "Event %s REST failed: %s (HTTP %d)", event_id, esp_err_to_name(http_err), status);
    }
    return mqtt_err != ESP_OK ? mqtt_err : http_err;
}

esp_err_t authenticate_card(const char *card_identifier, int64_t *remaining_capsules, int *http_status)
{
    if (http_status) *http_status = 0;
    esp_err_t err = begin_request();
    if (err != ESP_OK) return err;
    err = api_authenticate_card(&api_config, card_identifier, remaining_capsules, http_status);
    end_request();
    return err;
}

esp_err_t check_server_health(int *http_status)
{
    if (http_status) *http_status = 0;
    esp_err_t err = begin_request();
    if (err != ESP_OK) return err;
    err = api_check_health(&api_config, http_status);
    end_request();
    return err;
}

esp_err_t get_user_profile(const char *card_identifier, char *name, size_t size,
                           bool *is_admin, int *http_status)
{
    if (http_status) *http_status = 0;
    esp_err_t err = begin_request();
    if (err != ESP_OK) return err;
    err = api_get_user_profile(&api_config, card_identifier, name, size, is_admin, http_status);
    end_request();
    return err;
}