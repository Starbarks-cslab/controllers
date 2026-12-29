#include "mqtt/mqtt.h"

#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "mqtt_client.h"
#include "sdkconfig.h"

static const char *TAG = "mqtt";
static const char *MAIN_STATUS_TOPIC_FORMAT = "capsule-dispenser/v1/%s/main/status";
static const char *MODULE_STATUS_TOPIC_FORMAT = "capsule-dispenser/v1/%s/modules/%s/status";
static const char *EVENT_TOPIC_FORMAT = "capsule-dispenser/v1/%s/events";
static esp_mqtt_client_handle_t client;
/* The registered device ID, so the server can match the connection to its record. */
static const char client_id[] = CONFIG_MACHINE_DEVICE_ID;
static atomic_bool connected;

bool mqtt_is_connected(void)
{
    return atomic_load(&connected);
}

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data)
{
    (void)handler_args;
    (void)base;
    const esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
    case MQTT_EVENT_CONNECTED:
        atomic_store(&connected, true);
        ESP_LOGI(TAG, "Connected to broker");
        break;
    case MQTT_EVENT_DISCONNECTED:
        atomic_store(&connected, false);
        ESP_LOGW(TAG, "Disconnected from broker; reconnecting");
        break;
    case MQTT_EVENT_ERROR:
        if (event->error_handle != NULL) {
            ESP_LOGE(TAG, "MQTT transport error type %d",
                     (int)event->error_handle->error_type);
        }
        break;
    default:
        break;
    }
}

esp_err_t mqtt_init(void)
{
    if (client != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    if (client_id[0] == '\0' || strpbrk(client_id, "/+#")) {
        ESP_LOGE(TAG, "Device ID cannot be used as an MQTT client ID");
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err;

    esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_MACHINE_MQTT_BROKER_URI,
        .credentials.client_id = client_id,
    };
    if (strncmp(CONFIG_MACHINE_MQTT_BROKER_URI, "mqtts://", 8) == 0) {
        config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }
    if (CONFIG_MACHINE_MQTT_USERNAME[0] != '\0') {
        config.credentials.username = CONFIG_MACHINE_MQTT_USERNAME;
#ifdef CONFIG_MACHINE_MQTT_PASSWORD
        config.credentials.authentication.password = CONFIG_MACHINE_MQTT_PASSWORD;
#endif
    }
    client = esp_mqtt_client_init(&config);
    if (client == NULL) {
        ESP_LOGE(TAG, "Cannot create MQTT client");
        return ESP_ERR_NO_MEM;
    }

    err = esp_mqtt_client_register_event(client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL);
    if (err == ESP_OK) {
        err = esp_mqtt_client_start(client);
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot start MQTT client: %s", esp_err_to_name(err));
        esp_err_t destroy_err = esp_mqtt_client_destroy(client);
        if (destroy_err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot clean up MQTT client: %s", esp_err_to_name(destroy_err));
        }
        client = NULL;
        return err;
    }

    ESP_LOGI(TAG, "MQTT client started with ID %s", client_id);
    return ESP_OK;
}

esp_err_t mqtt_publish_main_status(const char *dispenser_id, const char *timestamp,
                                   const char *connection, const char *fault)
{
    if (client == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    if (dispenser_id == NULL || !*dispenser_id || strlen(dispenser_id) > 256 ||
        strchr(dispenser_id, '/') || strchr(dispenser_id, '+') || strchr(dispenser_id, '#') ||
        timestamp == NULL || !*timestamp || connection == NULL || fault == NULL || !*fault ||
        (strcmp(connection, "primary") != 0 && strcmp(connection, "fallback") != 0 &&
         strcmp(connection, "offline") != 0)) {
        return ESP_ERR_INVALID_ARG;
    }

    char topic[384];
    int topic_length = snprintf(topic, sizeof(topic), MAIN_STATUS_TOPIC_FORMAT, dispenser_id);
    if (topic_length < 0 || (size_t)topic_length >= sizeof(topic)) {
        ESP_LOGE(TAG, "Main-status topic is too long");
        return ESP_ERR_INVALID_SIZE;
    }

    cJSON *payload = cJSON_CreateObject();
    if (payload == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (!cJSON_AddStringToObject(payload, "dispenserId", dispenser_id) ||
        !cJSON_AddStringToObject(payload, "timestamp", timestamp) ||
        !cJSON_AddStringToObject(payload, "connection", connection) ||
        !cJSON_AddStringToObject(payload, "fault", fault)) {
        cJSON_Delete(payload);
        return ESP_ERR_NO_MEM;
    }

    char *json = cJSON_PrintUnformatted(payload);
    cJSON_Delete(payload);
    if (json == NULL) {
        return ESP_ERR_NO_MEM;
    }

    int message_id = esp_mqtt_client_publish(client, topic, json, 0, 1, 1);
    if (message_id >= 0) {
        ESP_LOGI(TAG, "Published main status (connection %s, fault %s)", connection, fault);
        ESP_LOGD(TAG, "%s (message %d): %s", topic, message_id, json);
    }
    cJSON_free(json);
    if (message_id < 0) {
        ESP_LOGE(TAG, "Cannot publish main status to %s (MQTT result %d)", topic, message_id);
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t mqtt_publish_module_status(const module_status_t *status, const char *flavor_id)
{
    if (client == NULL) {
        ESP_LOGE(TAG, "Cannot publish module status before MQTT initialization");
        return ESP_ERR_INVALID_STATE;
    }
    if (status == NULL || *status->dispenser_id == '\0' || *status->module_id == '\0' ||
        strpbrk(status->dispenser_id, "/+#") || strpbrk(status->module_id, "/+#")) {
        ESP_LOGE(TAG, "Invalid module-status topic identifiers");
        return ESP_ERR_INVALID_ARG;
    }
    char topic[128];
    int length = snprintf(topic, sizeof(topic), MODULE_STATUS_TOPIC_FORMAT,
                          status->dispenser_id, status->module_id);
    if (length < 0 || (size_t)length >= sizeof(topic)) {
        ESP_LOGE(TAG, "Module-status topic is too long");
        return ESP_ERR_INVALID_SIZE;
    }
    char *json = NULL;
    esp_err_t err = module_status_to_server_json(status, flavor_id, "main", &json);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot encode module status: %s", esp_err_to_name(err));
        return err;
    }
    int message_id = esp_mqtt_client_enqueue(client, topic, json, 0, 1, 1, true);
    if (message_id >= 0) {
        ESP_LOGD(TAG, "Queued module status to %s (message %d): %s", topic, message_id, json);
    }
    cJSON_free(json);
    if (message_id < 0) {
        ESP_LOGE(TAG, "Cannot queue module status to %s (MQTT result %d)", topic, message_id);
        return ESP_FAIL;
    }
    return ESP_OK;
}

esp_err_t mqtt_publish_operation_event(const char *dispenser_id, const char *json)
{
    if (client == NULL) {
        ESP_LOGE(TAG, "Cannot publish event before MQTT initialization");
        return ESP_ERR_INVALID_STATE;
    }
    if (!dispenser_id || !*dispenser_id || strlen(dispenser_id) > 256 ||
        strpbrk(dispenser_id, "/+#") || !json || !*json) {
        ESP_LOGE(TAG, "Invalid event topic or payload");
        return ESP_ERR_INVALID_ARG;
    }
    char topic[384];
    int length = snprintf(topic, sizeof(topic), EVENT_TOPIC_FORMAT, dispenser_id);
    if (length < 0 || (size_t)length >= sizeof(topic)) {
        ESP_LOGE(TAG, "Event topic is too long");
        return ESP_ERR_INVALID_SIZE;
    }
    int message_id = esp_mqtt_client_enqueue(client, topic, json, 0, 1, 0, true);
    if (message_id < 0) {
        ESP_LOGE(TAG, "Cannot queue event to %s (MQTT result %d)", topic, message_id);
        return ESP_FAIL;
    }
    ESP_LOGI(TAG, "Queued event to %s (message %d)", topic, message_id);
    return ESP_OK;
}
