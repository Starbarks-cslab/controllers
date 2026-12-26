#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "ble/module_status.h"

esp_err_t mqtt_init(void);
bool mqtt_is_connected(void);
esp_err_t mqtt_publish_main_status(const char *dispenser_id, const char *timestamp, const char *connection, const char *fault);
esp_err_t mqtt_publish_module_status(const module_status_t *status, const char *flavor_id);
esp_err_t mqtt_publish_operation_event(const char *dispenser_id, const char *json);
