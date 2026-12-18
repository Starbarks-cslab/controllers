#pragma once

#include "ble/module_status.h"

esp_err_t ble_status_start(void);
void ble_status_queue(const module_status_t *status, uint32_t subscription);
