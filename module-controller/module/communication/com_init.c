#include "com_init.h"

#include "esp_log.h"
#include "sdkconfig.h"

#include "ble/peripheral.h"
#include "module_mqtt.h"
#include "time_sync/time_sync.h"
#include "wifi/wifi.h"

static const char *TAG = "recover";

static ble_dispense_response_t reject_dispense(uint32_t request_id)
{
    (void)request_id;
    return BLE_DISPENSE_REJECTED;
}

void comms_init(void)
{
    static bool utc_ready;
    esp_err_t err;

    if (!wifi_station_is_started() && CONFIG_MODULE_WIFI_SSID[0] != '\0') {
        err = connect_wifi(CONFIG_MODULE_WIFI_SSID, CONFIG_MODULE_WIFI_PASSWORD);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "Wi-Fi connection failed: %s", esp_err_to_name(err));
        }
    }
    if (!utc_ready && wifi_station_is_started()) {
        err = time_sync_init();
        utc_ready = err == ESP_OK;
        if (!utc_ready) {
            ESP_LOGW(TAG, "UTC initialization failed: %s", esp_err_to_name(err));
        }
    }
    if (CONFIG_MODULE_MQTT_BROKER_URI[0] != '\0' && wifi_is_connected() &&
        !module_mqtt_is_enabled()) {
        err = module_mqtt_init();
        if (err != ESP_OK && err != ESP_ERR_NOT_FINISHED) {
            ESP_LOGW(TAG, "MQTT initialization failed: %s", esp_err_to_name(err));
        }
    }
    if (!ble_peripheral_is_initialized()) {
        err = ble_peripheral_init(CONFIG_MODULE_DISPENSER_ID, CONFIG_MODULE_ID, reject_dispense);
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "BLE initialization failed: %s", esp_err_to_name(err));
        }
    }
}
