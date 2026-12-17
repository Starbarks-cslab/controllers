#include "wifi/wifi.h"

#include <string.h>
#include <stdatomic.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_wifi.h"

static const char *TAG = "wifi";
static EventGroupHandle_t events;
static atomic_bool started;
static atomic_bool connecting;

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAILED_BIT BIT1

static esp_err_t start_connection(void)
{
    if (wifi_is_connected()) return ESP_OK;
    bool expected = false;
    if (!atomic_compare_exchange_strong(&connecting, &expected, true)) {
        return ESP_ERR_NOT_FINISHED;
    }
    esp_err_t err = ESP_OK;
#if CONFIG_IDF_TARGET_ESP32C3
    // The C3 intermittently times out during authentication at higher TX power.
    int8_t power;
    err = esp_wifi_set_max_tx_power(34); // 8.5 dBm in quarter-dBm units
    if (err == ESP_OK) err = esp_wifi_get_max_tx_power(&power);
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Wi-Fi TX limit: %d.%02d dBm", power / 4, (power % 4) * 25);
    } else {
        ESP_LOGE(TAG, "Cannot configure Wi-Fi TX limit: %s", esp_err_to_name(err));
    }
#endif
    if (err == ESP_OK) {
        ESP_LOGI(TAG, "Connecting to Wi-Fi");
        err = esp_wifi_connect();
    }
    if (err != ESP_OK) {
        atomic_store(&connecting, false);
    }
    return err;
}

static void wifi_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        esp_err_t err = start_connection();
        if (err != ESP_OK && err != ESP_ERR_NOT_FINISHED) {
            ESP_LOGE(TAG, "Cannot start connection: %s", esp_err_to_name(err));
            xEventGroupSetBits(events, WIFI_FAILED_BIT);
        }
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_STOP) {
        xEventGroupClearBits(events, WIFI_CONNECTED_BIT);
        atomic_store(&connecting, false);
        atomic_store(&started, false);
        xEventGroupSetBits(events, WIFI_FAILED_BIT);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *disconnected = data;
        ESP_LOGE(TAG, "Wi-Fi disconnected (reason %u)", (unsigned)disconnected->reason);
        ESP_LOGW(TAG, "AP " MACSTR ", RSSI %d dBm",
                 MAC2STR(disconnected->bssid), (int)disconnected->rssi);
        if (disconnected->reason == WIFI_REASON_AUTH_EXPIRE) {
            ESP_LOGW(TAG, "AP authentication timed out; check signal, hotspot client limits and blocked devices");
        }
        xEventGroupClearBits(events, WIFI_CONNECTED_BIT);
        xEventGroupSetBits(events, WIFI_FAILED_BIT);
        atomic_store(&connecting, false);
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *got_ip = data;
        ESP_LOGI(TAG, "Wi-Fi connected, IP: " IPSTR, IP2STR(&got_ip->ip_info.ip));
        xEventGroupClearBits(events, WIFI_FAILED_BIT);
        xEventGroupSetBits(events, WIFI_CONNECTED_BIT);
        atomic_store(&connecting, false);
    }
}

bool wifi_is_connected(void)
{
    return events != NULL && (xEventGroupGetBits(events) & WIFI_CONNECTED_BIT) != 0;
}

bool wifi_station_is_started(void)
{
    return atomic_load(&started);
}

esp_err_t wifi_reconnect(void)
{
    if (!atomic_load(&started)) return ESP_ERR_INVALID_STATE;
    return start_connection();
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

    // Resume partial initialization without duplicating the event loop, netif or handlers.
    static bool loop_ready, station_ready, driver_ready, wifi_handler_ready, ip_handler_ready;
    if (!events) {
        events = xEventGroupCreate();
        if (!events) return ESP_ERR_NO_MEM;
    }
    if (!loop_ready) {
        ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Cannot initialize network interfaces");
        ESP_RETURN_ON_ERROR(esp_event_loop_create_default(), TAG, "Cannot create event loop");
        loop_ready = true;
    }
    if (!station_ready) {
        ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta(), ESP_ERR_NO_MEM, TAG,
                            "Cannot create Wi-Fi interface");
        station_ready = true;
    }
    if (!driver_ready) {
        wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
        init_config.nvs_enable = 0;
        ESP_RETURN_ON_ERROR(esp_wifi_init(&init_config), TAG, "Cannot initialize Wi-Fi");
        driver_ready = true;
    }
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "Cannot select RAM Wi-Fi storage");
    if (!wifi_handler_ready) {
        ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, wifi_event, NULL),
                            TAG, "Cannot register Wi-Fi handler");
        wifi_handler_ready = true;
    }
    if (!ip_handler_ready) {
        ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, wifi_event, NULL),
                            TAG, "Cannot register IP handler");
        ip_handler_ready = true;
    }
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "Cannot set Wi-Fi mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &wifi_config), TAG, "Cannot configure Wi-Fi");
    xEventGroupClearBits(events, WIFI_CONNECTED_BIT | WIFI_FAILED_BIT);
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "Cannot start Wi-Fi");
    atomic_store(&started, true);

    EventBits_t bits = xEventGroupWaitBits(events, WIFI_CONNECTED_BIT | WIFI_FAILED_BIT,
                                            pdFALSE, pdFALSE, pdMS_TO_TICKS(30000));
    if (bits & WIFI_FAILED_BIT) return ESP_FAIL;
    if (!(bits & WIFI_CONNECTED_BIT)) return ESP_ERR_TIMEOUT;
    return ESP_OK;
}
