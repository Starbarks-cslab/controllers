#pragma once

#include "api/api_client.h"
#include "api/machine_snapshot.h"

esp_err_t get_machine_snapshot(machine_snapshot_t **snapshot, int *http_status, const api_client_config_t *config);