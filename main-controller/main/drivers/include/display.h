#pragma once

#include "esp_err.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "service/machine_snapshot.h"

esp_err_t display_init(void);
void display_update(const machine_state_snapshot_t *machine, const user_auth_snapshot_t *auth,
                    const machine_snapshot_t *identity);
