#pragma once

#include <stdbool.h>

#include "esp_err.h"

#define WIFI_DISCONNECTED_REASON "Wi-Fi disconnected"

esp_err_t connect_wifi(const char *ssid, const char *password);
bool wifi_is_connected(void);
bool wifi_station_is_started(void);
esp_err_t wifi_reconnect(void);
