#pragma once

#include <stdbool.h>
#include "esp_err.h"

esp_err_t module_mqtt_init(void);
bool module_mqtt_is_enabled(void);
bool module_mqtt_is_connected(void);
const char *module_mqtt_client_id(void);
int module_mqtt_enqueue(const char *topic, const char *json);
