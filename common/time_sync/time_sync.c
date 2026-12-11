#include "time_sync/time_sync.h"

#include <stdbool.h>
#include <stdatomic.h>
#include <time.h>

#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif_sntp.h"
#include "wifi/wifi.h"

static const char *TAG = "time_sync";
static atomic_bool initialized;
static atomic_bool synchronized;

static void on_time_sync(struct timeval *time)
{
    (void)time;
    atomic_store(&synchronized, true);
    ESP_LOGI(TAG, "UTC synchronized");
}

static void on_got_ip(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    (void)arg;
    (void)base;
    (void)id;
    (void)data;
    esp_err_t err = esp_netif_sntp_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot start SNTP: %s", esp_err_to_name(err));
    }
}

esp_err_t time_sync_init(void)
{
    if (atomic_load(&initialized)) return ESP_ERR_INVALID_STATE;

    esp_sntp_config_t config = ESP_NETIF_SNTP_DEFAULT_CONFIG("pool.ntp.org");
    config.start = false;
    config.wait_for_sync = false;
    config.sync_cb = on_time_sync;
    esp_err_t err = esp_netif_sntp_init(&config);
    if (err != ESP_OK) return err;

    err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, on_got_ip, NULL);
    if (err != ESP_OK) {
        esp_netif_sntp_deinit();
        return err;
    }
    atomic_store(&initialized, true);
    if (wifi_is_connected()) {
        err = esp_netif_sntp_start();
        if (err != ESP_OK) {
            ESP_LOGE(TAG, "Cannot start SNTP: %s", esp_err_to_name(err));
            esp_event_handler_unregister(IP_EVENT, IP_EVENT_STA_GOT_IP, on_got_ip);
            esp_netif_sntp_deinit();
            atomic_store(&initialized, false);
            return err;
        }
    }
    return ESP_OK;
}

esp_err_t time_sync_utc(char *buffer, size_t size)
{
    if (!buffer || size == 0) return ESP_ERR_INVALID_ARG;
    if (!atomic_load(&initialized)) return ESP_ERR_INVALID_STATE;
    if (!atomic_load(&synchronized)) return ESP_ERR_NOT_FINISHED;
    time_t now = time(NULL);
    struct tm utc;
    if (gmtime_r(&now, &utc) == NULL ||
        strftime(buffer, size, "%Y-%m-%dT%H:%M:%SZ", &utc) == 0) {
        return ESP_FAIL;
    }
    return ESP_OK;
}
