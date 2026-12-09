#include "wifi/wifi.h"

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "nvs_flash.h"

static const char *TAG = "wifi";
static EventGroupHandle_t events;
static bool started;

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAILED_BIT BIT1

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_err_t err = esp_wifi_connect();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot start connection: %s", esp_err_to_name(err));
            xEventGroupSetBits(events, WIFI_FAILED_BIT);
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnected = data;
        ESP_LOGE(TAG, "Wi-Fi disconnected (reason %u)", (unsigned)disconnected->reason);
        xEventGroupClearBits(events, WIFI_CONNECTED_BIT);
        xEventGroupSetBits(events, WIFI_FAILED_BIT);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        xEventGroupClearBits(events, WIFI_FAILED_BIT);
        xEventGroupSetBits(events, WIFI_CONNECTED_BIT);
    }
}

bool wifi_is_connected(void)
{
    return events != NULL && (xEventGroupGetBits(events) & WIFI_CONNECTED_BIT) != 0;
}

bool wifi_station_is_started(void)
{
    return started;
}

esp_err_t wifi_reconnect(void)
{
    if (!started) return ESP_ERR_INVALID_STATE;
    return esp_wifi_connect();
}

esp_err_t connect_wifi(const char *ssid, const char *password)
{
    if (!ssid || !password) {
        ESP_LOGE(TAG, "Wi-Fi SSID and password are required");
        return ESP_ERR_INVALID_ARG;
    }
    wifi_config_t wifi_config = {0};
    size_t ssid_length = strlen(ssid);
    size_t password_length = strlen(password);

    if (!ssid_length || ssid_length > sizeof(wifi_config.sta.ssid) ||
        password_length > sizeof(wifi_config.sta.password)) {
        ESP_LOGE(TAG, "Configure a valid Wi-Fi SSID and password");
        return ESP_ERR_INVALID_ARG;
    }
    
    memcpy(wifi_config.sta.ssid, ssid, ssid_length);
    memcpy(wifi_config.sta.password, password, password_length);

    events = xEventGroupCreate();
    if (!events) {
        return ESP_ERR_NO_MEM;
    }
    ESP_RETURN_ON_ERROR(nvs_flash_init(), TAG, "Cannot initialize NVS");
    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Cannot initialize network interfaces");
    ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "Cannot create event loop");
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta(), ESP_ERR_NO_MEM, TAG,
                        "Cannot create Wi-Fi interface");

    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init_config), TAG, "Cannot initialize Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL),
                        TAG, "Cannot register Wi-Fi handler");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL),
                        TAG, "Cannot register IP handler");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "Cannot set Wi-Fi mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_config), TAG, "Cannot configure Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "Cannot start Wi-Fi");
    started = true;

    EventBits_t bits = xEventGroupWaitBits(events, WIFI_CONNECTED_BIT | WIFI_FAILED_BIT,
                                            pdFALSE, pdFALSE, pdMS_TO_TICKS(30000));
    if (bits & WIFI_FAILED_BIT) return ESP_FAIL;
    if (!(bits & WIFI_CONNECTED_BIT)) return ESP_ERR_TIMEOUT;
    return ESP_OK;
}
