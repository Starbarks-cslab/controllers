#pragma once

#include "ble/module_status.h"

esp_err_t mqtt_status_start(void);
bool mqtt_status_ready(void);
void mqtt_status_queue(const module_status_t *status);
