#pragma once

#include "esp_err.h"
#include "service/machine_snapshot.h"

esp_err_t machine_identity_init(void);
esp_err_t machine_identity_refresh(int *status);
/* Records a BLE status of the module: it is present and holds weight_grams. */
esp_err_t machine_identity_observe_module(const char *module_id, double weight_grams);

const machine_snapshot_t *machine_identity_acquire(void);
void machine_identity_release(void);
