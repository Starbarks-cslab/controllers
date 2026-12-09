#pragma once

#include "api_client.h"
#include "machine_snapshot.h"

esp_err_t service_init(void);
esp_err_t get_machine_snapshot(machine_snapshot_t **snapshot, int *http_status);
esp_err_t publish_machine_status(const api_main_status_t *status, int *http_status);