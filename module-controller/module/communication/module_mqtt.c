#include "module_mqtt.h"

#include <stdatomic.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "mqtt_client.h"
#include "sdkconfig.h"

#include "task_config.h"
#include "wifi/wifi.h"

static const char *TAG = "module_mqtt";
static const char status_topic[] =
    "capsule-dispenser/v1/" CONFIG_MODULE_DISPENSER_ID "/modules/" CONFIG_MODULE_ID "/status";
static QueueHandle_t status_queue;
static _Atomic(esp_mqtt_client_handle_t) client;
static atomic_bool connected;

static void on_mqtt_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    esp_mqtt_event_handle_t event = data;
    switch ((esp_mqtt_event_id_t)id) {
    case MQTT_EVENT_CONNECTED:
        atomic_store(&connected, true);
        ESP_LOGI(TAG, "Connected to broker; publishing to %s", status_topic);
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
    uint8_t mac[6];
    esp_err_t err = esp_wifi_get_mac(WIFI_IF_STA, mac);
    if (err != ESP_OK) return err;

    char client_id[sizeof("module-controller-000000000000")];
    snprintf(client_id, sizeof(client_id), "module-controller-%02x%02x%02x%02x%02x%02x",
             (unsigned)mac[0], (unsigned)mac[1], (unsigned)mac[2],
             (unsigned)mac[3], (unsigned)mac[4], (unsigned)mac[5]);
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

static void mqtt_status_task(void *arg)
{
    (void)arg;
    module_status_t status;
    for (;;) {
        if (xQueueReceive(status_queue, &status, portMAX_DELAY) != pdTRUE) continue;
        if (!atomic_load(&connected)) continue;

        char *json = NULL;
        esp_err_t err = module_status_to_server_json(&status, CONFIG_MODULE_FLAVOR_ID, &json);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot encode module status: %s", esp_err_to_name(err));
            continue;
        }
        int message_id = esp_mqtt_client_enqueue(client, status_topic, json, 0, 1, 1, true);
        cJSON_free(json);
        if (message_id < 0) {
            ESP_LOGW(TAG, "Cannot queue MQTT module status (result %d)", message_id);
        }
    }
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
    if (status_queue == NULL) {
        status_queue = xQueueCreate(1, sizeof(module_status_t));
        if (status_queue == NULL) return ESP_ERR_NO_MEM;
        if (xTaskCreate(mqtt_status_task, "module_mqtt", MODULE_MQTT_STACK, NULL,
                        MODULE_MQTT_PRIORITY, NULL) != pdPASS) {
            vQueueDelete(status_queue);
            status_queue = NULL;
            return ESP_ERR_NO_MEM;
        }
    }
    return start_client();
}

bool module_mqtt_is_enabled(void)
{
    return client != NULL;
}

void module_mqtt_queue_status(const module_status_t *status)
{
    xQueueOverwrite(status_queue, status);
}
