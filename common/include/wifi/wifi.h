#pragma once

#include <stdbool.h>

#include "esp_err.h"

esp_err_t connect_wifi(const char *ssid, const char *password);
bool wifi_is_connected(void);
