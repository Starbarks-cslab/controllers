#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"

#include "ble/module_control.h"

#define MODULE_STATUS_JSON_SIZE 512

typedef struct {
    char dispenser_id[MODULE_CONTROL_ID_MAX_LEN + 1];
    char module_id[MODULE_CONTROL_ID_MAX_LEN + 1];
    char timestamp[21]; /* Empty when the BLE payload has timestamp: null. */
    char state[32];
    char fault[128];
    double weight_grams;
    bool ir_detected;
    uint32_t request_id; /* Zero for unsolicited telemetry. */
} module_status_t;

esp_err_t module_status_parse(const char *json, size_t length, module_status_t *status);
esp_err_t module_status_to_server_json(const module_status_t *status, const char *flavor_id,
                                     char **json);
