#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "cJSON.h"
#include "esp_err.h"
#include "ble/module_status.h"

typedef struct {
    const char *base_url;
    const char *device_id;
    const char *device_key;
    const char *server_cert_pem;
    bool allow_insecure_http_for_development;
} api_client_config_t;

typedef struct {
    const char *timestamp;
    const char *connection;
    const char *fault;
} api_main_status_t;

esp_err_t api_get_device_snapshot(const api_client_config_t *config, cJSON **response, int *http_status);
esp_err_t api_post_main_status(const api_client_config_t *config, const api_main_status_t *status, int *http_status);
esp_err_t api_post_module_status(const api_client_config_t *config, const module_status_t *status,
                                 const char *flavor_id, int *http_status);
esp_err_t api_post_operation_event(const api_client_config_t *config, const char *json, int *http_status);

esp_err_t api_get_flavors(const api_client_config_t *config, cJSON **response, int *http_status);
esp_err_t api_get_user_profile(const api_client_config_t *config, const char *card_identifier,
                               char *name, size_t size, bool *is_admin, int *http_status);
esp_err_t api_check_health(const api_client_config_t *config, int *http_status);
esp_err_t api_authenticate_card(const api_client_config_t *config, const char *card_identifier,
                                int64_t *remaining_capsules, int *http_status);
