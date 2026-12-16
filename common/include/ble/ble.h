#pragma once

#include <stdbool.h>
#include <stddef.h>

#include "esp_err.h"
#include "ble/module_status.h"

typedef struct {
    char json[MODULE_STATUS_JSON_SIZE];
    size_t length;
    uint32_t link_id;
    uint32_t received_tick;
} ble_module_message_t;

typedef void (*ble_module_callback_t)(const ble_module_message_t *message);

esp_err_t ble_init(ble_module_callback_t callback);
bool ble_is_ready(void);

/* Accept only parsed messages belonging to this dispenser. */
bool ble_accept_status(const ble_module_message_t *message, const module_status_t *status);
bool ble_module_available(const char *module_id, double *weight_grams);
esp_err_t ble_dispense(const char *module_id, uint32_t request_id);
/* ESP_ERR_NOT_FINISHED until a correlated indication, failure or deadline. */
esp_err_t ble_dispense_result(uint32_t request_id, char *reason, size_t size);
