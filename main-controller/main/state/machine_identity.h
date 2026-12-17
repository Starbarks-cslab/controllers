#pragma once

#include "esp_err.h"
#include "service/machine_snapshot.h"

esp_err_t machine_identity_init(void);
esp_err_t machine_identity_refresh(int *status);
esp_err_t machine_identity_observe_module(const char *module_id);

const machine_snapshot_t *machine_identity_acquire(void);
void machine_identity_release(void);
