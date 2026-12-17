#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

typedef enum {
    BLE_DISPENSE_ACCEPTED,
    BLE_DISPENSE_REJECTED,
    BLE_DISPENSE_BUSY,
} ble_dispense_response_t;

typedef ble_dispense_response_t (*ble_dispense_cb_t)(uint32_t request_id);

esp_err_t ble_peripheral_init(const char *dispenser_id, const char *module_id,
                             ble_dispense_cb_t on_dispense);
bool ble_peripheral_is_initialized(void);
bool ble_peripheral_is_subscribed(void);
bool ble_peripheral_indicate_status(const char *json, size_t length);
