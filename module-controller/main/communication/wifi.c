/* Wi-Fi station of the module controller. Connects with the settings of
 * config_comm.h and reconnects with exponential back-off after a disconnect. */

#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"

#include "esp_check.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"

#include "communication/communication.h"

#define CONNECTED_BIT BIT0

static const char *TAG = "comm_wifi";
static EventGroupHandle_t events;
static esp_timer_handle_t retry_timer;
static uint32_t retry_delay_ms = COMM_WIFI_RETRY_MIN_MS;

static void retry_connect(void *arg)
{
    (void)arg;
    esp_err_t err = esp_wifi_connect();
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot start reconnection: %s", esp_err_to_name(err));
    }
}

static void on_event(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "Joining \"%s\"", COMM_WIFI_SSID);
        retry_connect(NULL);
    } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
        const wifi_event_sta_disconnected_t *event = data;
        xEventGroupClearBits(events, CONNECTED_BIT);
        ESP_LOGW(TAG, "Disconnected (reason %u, RSSI %d dBm); retrying in %u ms",
                 (unsigned)event->reason, (int)event->rssi, (unsigned)retry_delay_ms);
        /* Retry from a timer so the event loop is never blocked. */
        esp_timer_stop(retry_timer);
        esp_timer_start_once(retry_timer, (uint64_t)retry_delay_ms * 1000);
        retry_delay_ms = retry_delay_ms * 2 > COMM_WIFI_RETRY_MAX_MS
                             ? COMM_WIFI_RETRY_MAX_MS : retry_delay_ms * 2;
    } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
        const ip_event_got_ip_t *event = data;
        ESP_LOGI(TAG, "Connected, address " IPSTR, IP2STR(&event->ip_info.ip));
        retry_delay_ms = COMM_WIFI_RETRY_MIN_MS;
        xEventGroupSetBits(events, CONNECTED_BIT);
    }
}

esp_err_t comm_wifi_init(void)
{
    if (events != NULL) {
        return ESP_ERR_INVALID_STATE;
    }

    wifi_config_t config = {
        .sta = {
            .threshold.authmode = COMM_WIFI_PASSWORD[0] ? WIFI_AUTH_WPA2_PSK : WIFI_AUTH_OPEN,
            .sae_pwe_h2e = WPA3_SAE_PWE_BOTH,
        },
    };
    if (strlen(COMM_WIFI_SSID) == 0 || strlen(COMM_WIFI_SSID) > sizeof(config.sta.ssid) ||
        strlen(COMM_WIFI_PASSWORD) >= sizeof(config.sta.password)) {
        ESP_LOGE(TAG, "Set a valid COMM_WIFI_SSID and COMM_WIFI_PASSWORD in config_comm.h");
        return ESP_ERR_INVALID_ARG;
    }
    memcpy(config.sta.ssid, COMM_WIFI_SSID, strlen(COMM_WIFI_SSID));
    memcpy(config.sta.password, COMM_WIFI_PASSWORD, strlen(COMM_WIFI_PASSWORD));

    events = xEventGroupCreate();
    ESP_RETURN_ON_FALSE(events != NULL, ESP_ERR_NO_MEM, TAG, "Cannot create event group");

    const esp_timer_create_args_t timer_args = {
        .callback = retry_connect,
        .name = "wifi_retry",
    };
    ESP_RETURN_ON_ERROR(esp_timer_create(&timer_args, &retry_timer), TAG, "Cannot create retry timer");

    ESP_RETURN_ON_ERROR(esp_netif_init(), TAG, "Cannot initialize network interfaces");
    esp_err_t err = esp_event_loop_create_default();
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) { /* already created is fine */
        ESP_LOGE(TAG, "Cannot create event loop: %s", esp_err_to_name(err));
        return err;
    }
    ESP_RETURN_ON_FALSE(esp_netif_create_default_wifi_sta() != NULL, ESP_ERR_NO_MEM, TAG,
                        "Cannot create Wi-Fi interface");

    wifi_init_config_t init = WIFI_INIT_CONFIG_DEFAULT();
    init.nvs_enable = 0; /* sdkconfig.defaults keeps Wi-Fi data out of NVS */
    ESP_RETURN_ON_ERROR(esp_wifi_init(&init), TAG, "Cannot initialize Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_wifi_set_storage(WIFI_STORAGE_RAM), TAG, "Cannot select RAM storage");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, on_event, NULL),
                        TAG, "Cannot register Wi-Fi handler");
    ESP_RETURN_ON_ERROR(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_event, NULL),
                        TAG, "Cannot register IP handler");
    ESP_RETURN_ON_ERROR(esp_wifi_set_mode(WIFI_MODE_STA), TAG, "Cannot set station mode");
    ESP_RETURN_ON_ERROR(esp_wifi_set_config(WIFI_IF_STA, &config), TAG, "Cannot configure Wi-Fi");
    ESP_RETURN_ON_ERROR(esp_wifi_start(), TAG, "Cannot start Wi-Fi");
    return ESP_OK;
}

esp_err_t comm_wifi_wait_connected(uint32_t timeout_ms)
{
    if (events == NULL) {
        return ESP_ERR_INVALID_STATE;
    }
    EventBits_t bits = xEventGroupWaitBits(events, CONNECTED_BIT, pdFALSE, pdTRUE,
                                           pdMS_TO_TICKS(timeout_ms));
    return (bits & CONNECTED_BIT) ? ESP_OK : ESP_ERR_TIMEOUT;
}

bool comm_wifi_is_connected(void)
{
    return events != NULL && (xEventGroupGetBits(events) & CONNECTED_BIT) != 0;
}
