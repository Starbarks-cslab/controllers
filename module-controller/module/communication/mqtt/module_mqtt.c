#include "module_mqtt.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "mqtt_client.h"
#include "sdkconfig.h"

#include "mqtt_status.h"
#include "wifi/wifi.h"

static const char *TAG = "module_mqtt";
static _Atomic(esp_mqtt_client_handle_t) client;
static atomic_bool connected;
/* The registered module ID, so the server can match the connection to its record. */
static const char client_id[] = CONFIG_MODULE_ID;

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    esp_mqtt_event_handle_t event = data;
    switch ((esp_mqtt_event_id_t)id) {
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
            ESP_LOGE(TAG, "MQTT connection error type %d", (int)event->error_handle->error_type);
        }
        break;
    default:
        break;
    }
}

static esp_err_t start_client(void)
{
    /* The ID is also a topic level of the peripheral report. */
    if (client_id[0] == '\0' || strpbrk(client_id, "/+#")) {
        ESP_LOGE(TAG, "Module ID cannot be used as an MQTT client ID");
        return ESP_ERR_INVALID_ARG;
    }
    esp_err_t err;
    esp_mqtt_client_config_t config = {
        .broker.address.uri = CONFIG_MODULE_MQTT_BROKER_URI,
        .credentials.client_id = client_id,
        .outbox.limit = 4096,
    };
    if (strncmp(CONFIG_MODULE_MQTT_BROKER_URI, "mqtts://", 8) == 0) {
        config.broker.verification.crt_bundle_attach = esp_crt_bundle_attach;
    }
    if (CONFIG_MODULE_MQTT_USERNAME[0] != '\0') {
        config.credentials.username = CONFIG_MODULE_MQTT_USERNAME;
#ifdef CONFIG_MODULE_MQTT_PASSWORD
        config.credentials.authentication.password = CONFIG_MODULE_MQTT_PASSWORD;
#endif
    }
    esp_mqtt_client_handle_t new_client = esp_mqtt_client_init(&config);
    if (new_client == NULL) return ESP_FAIL;

    err = esp_mqtt_client_register_event(new_client, ESP_EVENT_ANY_ID, on_mqtt_event, NULL);
    if (err == ESP_OK) {
        err = esp_mqtt_client_start(new_client);
    }
    if (err != ESP_OK) {
        esp_err_t destroy_err = esp_mqtt_client_destroy(new_client);
        if (destroy_err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot clean up MQTT client: %s", esp_err_to_name(destroy_err));
        }
        return err;
    }

    client = new_client;
    return ESP_OK;
}

const char *module_mqtt_client_id(void)
{
    return client_id;
}

bool module_mqtt_is_connected(void)
{
    return atomic_load(&connected);
}

int module_mqtt_enqueue(const char *topic, const char *json)
{
    return esp_mqtt_client_enqueue(client, topic, json, 0, 1, 1, true);
}

esp_err_t module_mqtt_init(void)
{
    if (client != NULL) return ESP_OK;
    if (CONFIG_MODULE_MQTT_BROKER_URI[0] == '\0') {
        ESP_LOGI(TAG, "Direct MQTT status disabled (no broker configured)");
        return ESP_OK;
    }
    if (strncmp(CONFIG_MODULE_MQTT_BROKER_URI, "mqtts://", 8) != 0 &&
        strncmp(CONFIG_MODULE_MQTT_BROKER_URI, "mqtt://", 7) != 0) {
        ESP_LOGE(TAG, "Configure an mqtts:// or mqtt:// broker URI");
        return ESP_ERR_INVALID_ARG;
    }
    if (CONFIG_MODULE_FLAVOR_ID[0] == '\0') {
        ESP_LOGE(TAG, "Direct MQTT requires the module's registered flavor ID");
        return ESP_ERR_INVALID_ARG;
    }

    if (!wifi_is_connected()) return ESP_ERR_NOT_FINISHED;
    esp_err_t err = mqtt_status_start();
    if (err != ESP_OK) return err;
    return start_client();
}

bool module_mqtt_is_enabled(void)
{
    return client != NULL;
}
