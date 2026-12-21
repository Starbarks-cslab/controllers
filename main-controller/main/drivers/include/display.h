#pragma once

#include "esp_err.h"
#include "state/machine_state.h"

esp_err_t display_init(void);
void display_update(const machine_state_snapshot_t *machine, const char *selection);
