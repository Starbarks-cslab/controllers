#pragma once

#include <stdbool.h>

#include "cJSON.h"
#include "esp_err.h"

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

esp_err_t api_get_flavors(const api_client_config_t *config, cJSON **response, int *http_status);
