#pragma once

#include "esp_err.h"
#include "service/machine_snapshot.h"

#define MACHINE_IDENTITY_FAILURE_REASON "Identity refresh failed"

esp_err_t machine_identity_init(void);
void machine_identity_task(void *arg);
void machine_identity_wait_ready(void);

const machine_snapshot_t *machine_identity_acquire(void);
void machine_identity_release(void);
