#pragma once

#include "ble/module_status.h"

esp_err_t module_mqtt_init(void);
bool module_mqtt_is_enabled(void);
void module_mqtt_queue_status(const module_status_t *status);
