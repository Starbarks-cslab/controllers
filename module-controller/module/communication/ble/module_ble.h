#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t module_ble_init(void);
bool module_ble_is_initialized(void);
uint32_t module_ble_subscription(void);
bool module_ble_indicate(uint32_t subscription, const char *json, size_t length);
