#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "esp_err.h"

esp_err_t module_ble_init(void);
bool module_ble_is_initialized(void);
uint32_t module_ble_subscription(void);
bool module_ble_indicate(uint32_t subscription, const char *json, size_t length);

/* Status indications since boot. The central's BLE stack confirms each one. */
typedef struct {
    uint32_t sent;       /* handed to the stack */
    uint32_t confirmed;  /* confirmed by the central */
    uint32_t failed;     /* timed out, rejected or cut off by a disconnect */
    bool awaiting;       /* the last one sent has no outcome yet */
} module_ble_delivery_t;

module_ble_delivery_t module_ble_delivery(void);
