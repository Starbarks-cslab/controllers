#pragma once

#include "api_client.h"
#include "machine_snapshot.h"

esp_err_t service_init(void);
const char *service_device_id(void);
esp_err_t get_machine_snapshot(machine_snapshot_t **snapshot, int *http_status);
esp_err_t publish_machine_status(const api_main_status_t *status, int *http_status);
void report_machine_status(void);
void report_module_status(const module_status_t *status);
esp_err_t report_dispense_success(const char *module_id, const char *flavor_id, const char *card_identifier);
esp_err_t authenticate_card(const char *card_identifier, int64_t *remaining_capsules, int *http_status);
esp_err_t get_user_profile(const char *card_identifier, char *name, size_t size,
                           bool *is_admin, int *http_status);
esp_err_t check_server_health(int *http_status);
