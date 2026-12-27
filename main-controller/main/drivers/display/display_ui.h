#pragma once

#include "display.h"

void display_ui_init(void);
void display_ui_update(const machine_state_snapshot_t *machine, const user_auth_snapshot_t *auth, const machine_snapshot_t *identity);
