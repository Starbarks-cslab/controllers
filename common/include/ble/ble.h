#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"
#include "ble/module_status.h"

typedef struct {
    char json[MODULE_STATUS_JSON_SIZE];
    size_t length;
} ble_module_message_t;

typedef void (*ble_module_callback_t)(const ble_module_message_t *message);

esp_err_t ble_init(ble_module_callback_t callback);
bool ble_is_ready(void);
