#include "mqtt_status.h"

#include "cJSON.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "module_mqtt.h"
#include "task_config.h"
#include "wifi/wifi.h"

static const char *TAG = "mqtt_status";
static const char status_topic[] =
    "capsule-dispenser/v1/" CONFIG_MODULE_DISPENSER_ID "/modules/" CONFIG_MODULE_ID "/status";
static QueueHandle_t status_queue;

static void mqtt_status_task(void *arg)
{
    (void)arg;
    module_status_t status;
    for (;;) {
        if (xQueueReceive(status_queue, &status, portMAX_DELAY) != pdTRUE) continue;
        if (!module_mqtt_is_connected()) continue;

        char *json = NULL;
        esp_err_t err = module_status_to_server_json(&status, CONFIG_MODULE_FLAVOR_ID, NULL, &json);
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot encode module status: %s", esp_err_to_name(err));
            continue;
        }
        int message_id = module_mqtt_enqueue(status_topic, json);
        cJSON_free(json);
        if (message_id < 0) {
            ESP_LOGW(TAG, "Cannot queue MQTT module status (result %d)", message_id);
        }
    }
}

esp_err_t mqtt_status_start(void)
{
    if (status_queue) return ESP_OK;
    status_queue = xQueueCreate(1, sizeof(module_status_t));
    if (!status_queue) return ESP_ERR_NO_MEM;
    if (xTaskCreate(mqtt_status_task, "module_mqtt", MODULE_MQTT_STACK, NULL,
                    MODULE_MQTT_PRIORITY, NULL) != pdPASS) {
        vQueueDelete(status_queue);
        status_queue = NULL;
        return ESP_ERR_NO_MEM;
    }
    ESP_LOGI(TAG, "Publishing to %s", status_topic);
    return ESP_OK;
}

bool mqtt_status_ready(void)
{
    return module_mqtt_is_enabled() && wifi_is_connected();
}

void mqtt_status_queue(const module_status_t *status)
{
    xQueueOverwrite(status_queue, status);
}
