#include "recover.h"

#include "esp_event.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "communication/com_init.h"
#include "task_config.h"
#include "wifi/wifi.h"

static const char *TAG = "recover";
enum { GOT_IP = BIT0, DISCONNECTED = BIT1, MAX_RETRIES = 5 };

static void wifi_changed(void *arg, esp_event_base_t base, int32_t id, void *data)
{
    // Preserve a successful connection even if it drops before the task wakes.
    xTaskNotify(arg, base == IP_EVENT ? GOT_IP : DISCONNECTED, eSetBits);
}

void recover_task(void *arg)
{
    (void)arg;
    TaskHandle_t task = xTaskGetCurrentTaskHandle();
    bool watching_disconnect = false;
    bool watching_ip = false;
    unsigned retries = 0;
    TickType_t last_check = xTaskGetTickCount();
    const TickType_t period = pdMS_TO_TICKS(RECOVER_PERIOD_MS);
    for (;;) {
        if (wifi_station_is_started() && !watching_disconnect) {
            esp_err_t err = esp_event_handler_register(WIFI_EVENT, WIFI_EVENT_STA_DISCONNECTED,
                                                       wifi_changed, task);
            watching_disconnect = err == ESP_OK;
            ESP_ERROR_CHECK_WITHOUT_ABORT(err);
        }
        if (wifi_station_is_started() && !watching_ip) {
            esp_err_t err = esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                                       wifi_changed, task);
            watching_ip = err == ESP_OK;
            ESP_ERROR_CHECK_WITHOUT_ABORT(err);
        }
        if (wifi_is_connected() || !wifi_station_is_started()) retries = 0;
        TickType_t elapsed = xTaskGetTickCount() - last_check;
        if (elapsed >= period) {
            comms_init();
            last_check = xTaskGetTickCount();
            continue;
        }
        bool retry = wifi_station_is_started() && !wifi_is_connected() && retries < MAX_RETRIES;
        TickType_t wait = retry ? pdMS_TO_TICKS(2000) : period - elapsed;
        uint32_t events;
        if (xTaskNotifyWait(0, UINT32_MAX, &events, wait) == pdTRUE) {
            if (events & GOT_IP) retries = 0;
            if (!wifi_is_connected() && retries == MAX_RETRIES) {
                ESP_LOGW(TAG, "Wi-Fi retries exhausted");
            }
            continue;
        }
        if (!retry || wifi_is_connected()) continue;
        esp_err_t err = wifi_reconnect();
        if (err == ESP_ERR_NOT_FINISHED) continue;
        ++retries;
        ESP_LOGI(TAG, "Wi-Fi retry %u/%d", retries, MAX_RETRIES);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Cannot start Wi-Fi retry: %s", esp_err_to_name(err));
        }
    }
}