#include "api_client.h"

#include <stdbool.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_http_client.h"
#include "esp_log.h"
#include "state/user_auth.h"

#define API_MAX_BASE_URL_LENGTH 512
#define API_MAX_DEVICE_ID_LENGTH 256
#define API_MAX_RESPONSE_SIZE (32 * 1024)
#define API_TIMEOUT_MS 10000

static const char *TAG = "api_client";

typedef struct {
    char *data;
    size_t length;
    size_t capacity;
    bool overflow;
    bool allocation_failed;
} response_buffer_t;

static esp_err_t receive_response(esp_http_client_event_t *event)
{
    response_buffer_t *buffer = event->user_data;
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0) {
        return ESP_OK;
    }

    if (buffer->overflow || buffer->allocation_failed) {
        return ESP_FAIL;
    }
    size_t length = (size_t)event->data_len;
    if (length > API_MAX_RESPONSE_SIZE - buffer->length) {
        buffer->overflow = true;
        return ESP_FAIL;
    }
    size_t required = buffer->length + length + 1;
    if (required > buffer->capacity) {
        size_t capacity = buffer->capacity;
        while (capacity < required) {
            capacity *= 2;
        }
        if (capacity > API_MAX_RESPONSE_SIZE + 1) {
            capacity = API_MAX_RESPONSE_SIZE + 1;
        }
        char *data = realloc(buffer->data, capacity);
        if (!data) {
            buffer->allocation_failed = true;
            return ESP_FAIL;
        }
        buffer->data = data;
        buffer->capacity = capacity;
    }
    memcpy(buffer->data + buffer->length, event->data, length);
    buffer->length += length;
    buffer->data[buffer->length] = '\0';
    return ESP_OK;
}

static bool valid_base_url(const char *url, bool allow_http)
{
    return url && strlen(url) <= API_MAX_BASE_URL_LENGTH &&
           (strncmp(url, "https://", 8) == 0 ||
            (allow_http && strncmp(url, "http://", 7) == 0)) &&
           strpbrk(url, "?#@\r\n") == NULL;
}

static bool valid_device_key(const char *key)
{
    return key && *key && strpbrk(key, "\r\n") == NULL;
}

static char *encode_device_id(const char *id)
{
    size_t length = strlen(id);
    char *encoded = malloc(length * 3 + 1);
    if (!encoded) {
        return NULL;
    }

    static const char hex[] = "0123456789ABCDEF";
    char *out = encoded;
    for (const unsigned char *p = (const unsigned char *)id; *p; ++p) {
        if ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') ||
            (*p >= '0' && *p <= '9') || *p == '-' || *p == '_' ||
            *p == '.' || *p == '~') {
            *out++ = (char)*p;
        } else {
            *out++ = '%';
            *out++ = hex[*p >> 4];
            *out++ = hex[*p & 0x0f];
        }
    }
    *out = '\0';
    return encoded;
}

static char *device_status_path(const char *device_id)
{
    char *id = encode_device_id(device_id);
    if (!id) return NULL;
    const char *prefix = "/api/v1/realtime/devices/";
    const char *suffix = "/status";
    size_t path_size = strlen(prefix) + strlen(id) + strlen(suffix) + 1;
    char *path = malloc(path_size);
    if (path) snprintf(path, path_size, "%s%s%s", prefix, id, suffix);
    free(id);
    return path;
}

static char *module_status_path(const char *device_id, const char *module_id)
{
    char *device = encode_device_id(device_id);
    char *module = encode_device_id(module_id);
    if (!device || !module) {
        free(device);
        free(module);
        return NULL;
    }
    const char *format = "/api/v1/realtime/devices/%s/modules/%s/status";
    size_t size = strlen(format) + strlen(device) + strlen(module) + 1;
    char *path = malloc(size);
    if (path) snprintf(path, size, format, device, module);
    free(device);
    free(module);
    return path;
}

static esp_err_t request_json(const api_client_config_t *config, const char *path,
                              const char *header_name, const char *header_value, const char *request_body,
                              cJSON **response, int *http_status)
{
    size_t base_length = strlen(config->base_url);
    while (base_length > 0 && config->base_url[base_length - 1] == '/') {
        --base_length;
    }
    size_t url_size = base_length + strlen(path) + 1;
    char *url = malloc(url_size);
    char *body = malloc(1);
    if (!url || !body) {
        ESP_LOGE(TAG, "Cannot allocate request URL or response buffer");
        free(url);
        free(body);
        return ESP_ERR_NO_MEM;
    }
    snprintf(url, url_size, "%.*s%s", (int)base_length, config->base_url, path);
    body[0] = '\0';
    response_buffer_t buffer = {.data = body, .capacity = 1};

    esp_http_client_config_t http_config = {
        .url = url,
        .cert_pem = config->server_cert_pem,
        .event_handler = receive_response,
        .user_data = &buffer,
        .timeout_ms = API_TIMEOUT_MS,
        .disable_auto_redirect = true,
    };
    esp_http_client_handle_t client = esp_http_client_init(&http_config);
    if (!client) {
        ESP_LOGE(TAG, "Cannot initialize HTTP client");
        free(url);
        free(body);
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = ESP_OK;
    if (header_name) {
        err = esp_http_client_set_header(client, header_name, header_value);
    }
    if (err == ESP_OK && request_body != NULL) {
        err = esp_http_client_set_method(client, HTTP_METHOD_POST);
        if (err == ESP_OK) err = esp_http_client_set_header(client, "Content-Type", "application/json");
        if (err == ESP_OK) err = esp_http_client_set_post_field(client, request_body, (int)strlen(request_body));
    }
    if (err == ESP_OK) {
        err = esp_http_client_perform(client);
        int status = esp_http_client_get_status_code(client);
        if (http_status) {
            *http_status = status;
        }
        if (buffer.overflow) {
            ESP_LOGE(TAG, "Response exceeds %d bytes", API_MAX_RESPONSE_SIZE);
            err = ESP_ERR_INVALID_SIZE;
        } else if (buffer.allocation_failed) {
            ESP_LOGE(TAG, "Cannot grow response buffer");
            err = ESP_ERR_NO_MEM;
        } else if (err == ESP_OK && (status < 200 || status >= 300)) {
            ESP_LOGE(TAG, "HTTP request failed with status %d", status);
            err = ESP_FAIL;
        }
    }
    if (err == ESP_OK && memchr(buffer.data, '\0', buffer.length)) {
        ESP_LOGE(TAG, "Response contains an embedded NUL");
        err = ESP_ERR_INVALID_RESPONSE;
    }
    if (err == ESP_OK) {
        *response = cJSON_ParseWithOpts(buffer.data, NULL, 1);
        if (!*response) {
            ESP_LOGE(TAG, "Response is not valid JSON");
            err = ESP_ERR_INVALID_RESPONSE;
        }
    }
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Request failed: %s", esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);
    free(url);
    free(buffer.data);
    return err;
}

static bool valid_config(const api_client_config_t *config)
{
    return config &&
           valid_base_url(config->base_url, config->allow_insecure_http_for_development) &&
           (strncmp(config->base_url, "http://", 7) == 0 ||
            (config->server_cert_pem && *config->server_cert_pem));
}

esp_err_t api_get_device_snapshot(const api_client_config_t *config, cJSON **response, int *http_status)
{
    if (http_status) {
        *http_status = 0;
    }
    if (!response) {
        return ESP_ERR_INVALID_ARG;
    }
    *response = NULL;
    if (!valid_config(config) || !valid_device_key(config->device_key) ||
        !config->device_id || !*config->device_id ||
        strlen(config->device_id) > API_MAX_DEVICE_ID_LENGTH) {
        return ESP_ERR_INVALID_ARG;
    }

    char *path = device_status_path(config->device_id);
    if (!path) return ESP_ERR_NO_MEM;
    esp_err_t err = request_json(config, path, "X-Device-Key", config->device_key, NULL, response, http_status);
    free(path);
    if (err == ESP_OK &&
        (!cJSON_IsObject(*response) ||
         !cJSON_IsObject(cJSON_GetObjectItemCaseSensitive(*response, "device")) ||
         !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(*response, "modules")))) {
        ESP_LOGE(TAG, "Invalid device snapshot");
        cJSON_Delete(*response);
        *response = NULL;
        return ESP_ERR_INVALID_RESPONSE;
    }
    return err;
}

esp_err_t api_get_flavors(const api_client_config_t *config,
                          cJSON **response, int *http_status)
{
    if (http_status) {
        *http_status = 0;
    }
    if (!response) {
        return ESP_ERR_INVALID_ARG;
    }
    *response = NULL;
    if (!valid_config(config)) {
        return ESP_ERR_INVALID_ARG;
    }

    esp_err_t err = request_json(config, "/api/v1/flavors", NULL, NULL, NULL, response, http_status);
    if (err == ESP_OK && (!cJSON_IsObject(*response) || !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(*response, "items")))) {
        ESP_LOGE(TAG, "Invalid flavors response");
        cJSON_Delete(*response);
        *response = NULL;
        return ESP_ERR_INVALID_RESPONSE;
    }
    return err;
}

esp_err_t api_check_health(const api_client_config_t *config, int *http_status)
{
    if (http_status) *http_status = 0;
    if (!valid_config(config)) return ESP_ERR_INVALID_ARG;

    cJSON *response = NULL;
    esp_err_t err = request_json(config, "/health", NULL, NULL, NULL, &response, http_status);
    if (err == ESP_OK && (!cJSON_IsObject(response) ||
                          !cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(response, "ready")))) {
        ESP_LOGE(TAG, "Server health response is not ready");
        err = ESP_ERR_INVALID_RESPONSE;
    }
    cJSON_Delete(response);
    return err;
}

esp_err_t api_post_main_status(const api_client_config_t *config, const api_main_status_t *status, int *http_status)
{
    if (http_status) *http_status = 0;
    if (!valid_config(config) || !valid_device_key(config->device_key) ||
        !config->device_id || !*config->device_id ||
        strlen(config->device_id) > API_MAX_DEVICE_ID_LENGTH || !status ||
        !status->timestamp || !*status->timestamp || !status->connection || !status->fault || !*status->fault ||
        (strcmp(status->connection, "primary") != 0 && strcmp(status->connection, "fallback") != 0 &&
         strcmp(status->connection, "offline") != 0)) {
        ESP_LOGE(TAG, "Invalid main status or API configuration");
        return ESP_ERR_INVALID_ARG;
    }

    char *path = device_status_path(config->device_id);
    cJSON *body = cJSON_CreateObject();
    if (!path || !body) {
        free(path);
        cJSON_Delete(body);
        return ESP_ERR_NO_MEM;
    }
    if (!cJSON_AddStringToObject(body, "dispenserId", config->device_id) ||
        !cJSON_AddStringToObject(body, "timestamp", status->timestamp) ||
        !cJSON_AddStringToObject(body, "connection", status->connection) ||
        !cJSON_AddStringToObject(body, "fault", status->fault)) {
        free(path);
        cJSON_Delete(body);
        return ESP_ERR_NO_MEM;
    }
    char *json = cJSON_PrintUnformatted(body);
    cJSON_Delete(body);
    if (!json) {
        free(path);
        return ESP_ERR_NO_MEM;
    }
    cJSON *response = NULL;
    esp_err_t err = request_json(config, path, "X-Device-Key", config->device_key, json, &response, http_status);
    free(path);
    cJSON_free(json);
    if (err == ESP_OK) {
        const cJSON *result = cJSON_GetObjectItemCaseSensitive(response, "result");
        if (!cJSON_IsString(result) || !result->valuestring || strcmp(result->valuestring, "applied") != 0) {
            ESP_LOGE(TAG, "Status was not applied: %s",
                     cJSON_IsString(result) && result->valuestring ? result->valuestring : "invalid response");
            err = ESP_ERR_INVALID_RESPONSE;
        }
    }
    cJSON_Delete(response);
    return err;
}

esp_err_t api_post_module_status(const api_client_config_t *config, const module_status_t *status,
                                 const char *flavor_id, int *http_status)
{
    if (http_status) *http_status = 0;
    if (!valid_config(config) || !valid_device_key(config->device_key) ||
        !config->device_id || !*config->device_id ||
        strlen(config->device_id) > API_MAX_DEVICE_ID_LENGTH || !status ||
        strcmp(config->device_id, status->dispenser_id) != 0 || !*status->module_id) {
        ESP_LOGE(TAG, "Invalid module status or API configuration");
        return ESP_ERR_INVALID_ARG;
    }
    char *json = NULL;
    esp_err_t err = module_status_to_server_json(status, flavor_id, &json);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot encode module status: %s", esp_err_to_name(err));
        return err;
    }
    char *path = module_status_path(config->device_id, status->module_id);
    if (!path) {
        cJSON_free(json);
        return ESP_ERR_NO_MEM;
    }
    cJSON *response = NULL;
    err = request_json(config, path, "X-Device-Key", config->device_key, json, &response, http_status);
    free(path);
    cJSON_free(json);
    if (err == ESP_OK) {
        const cJSON *result = cJSON_GetObjectItemCaseSensitive(response, "result");
        if (!cJSON_IsString(result) ||
            (strcmp(result->valuestring, "applied") != 0 &&
             strcmp(result->valuestring, "stale") != 0)) {
            ESP_LOGE(TAG, "Invalid module-status result");
            err = ESP_ERR_INVALID_RESPONSE;
        }
    }
    cJSON_Delete(response);
    return err;
}

esp_err_t api_post_operation_event(const api_client_config_t *config, const char *json, int *http_status)
{
    if (http_status) *http_status = 0;
    if (!valid_config(config) || !valid_device_key(config->device_key) ||
        !config->device_id || !*config->device_id ||
        strlen(config->device_id) > API_MAX_DEVICE_ID_LENGTH || !json || !*json) {
        ESP_LOGE(TAG, "Invalid event or API configuration");
        return ESP_ERR_INVALID_ARG;
    }

    char *id = encode_device_id(config->device_id);
    if (!id) return ESP_ERR_NO_MEM;
    const char *format = "/api/v1/realtime/devices/%s/events";
    size_t size = strlen(format) + strlen(id) + 1;
    char *path = malloc(size);
    if (!path) {
        free(id);
        return ESP_ERR_NO_MEM;
    }
    snprintf(path, size, format, id);
    free(id);

    cJSON *response = NULL;
    esp_err_t err = request_json(config, path, "X-Device-Key", config->device_key, json, &response, http_status);
    free(path);
    if (err == ESP_OK) {
        const cJSON *result = cJSON_GetObjectItemCaseSensitive(response, "result");
        if (!cJSON_IsString(result) || !result->valuestring ||
            (strcmp(result->valuestring, "applied") != 0 && strcmp(result->valuestring, "duplicate") != 0)) {
            ESP_LOGE(TAG, "Invalid event result");
            err = ESP_ERR_INVALID_RESPONSE;
        }
    }
    cJSON_Delete(response);
    return err;
}

esp_err_t api_authenticate_card(const api_client_config_t *config, const char *card_identifier,
                                int64_t *remaining_capsules, int *http_status)
{
    if (http_status) *http_status = 0;
    if (!valid_config(config) || !user_auth_valid_card_identifier(card_identifier) || !remaining_capsules) {
        ESP_LOGE(TAG, "Invalid card or API configuration");
        return ESP_ERR_INVALID_ARG;
    }

    cJSON *response = NULL;
    esp_err_t err = request_json(config, "/api/v1/users/me/budget", "X-Card-Identifier",
                                 card_identifier, NULL, &response, http_status);
    if (err == ESP_OK) {
        const cJSON *budget = cJSON_GetObjectItemCaseSensitive(response, "remainingCapsules");
        if (!cJSON_IsObject(response) || !cJSON_IsNumber(budget) ||
            !isfinite(budget->valuedouble) || budget->valuedouble < 0 ||
            budget->valuedouble > 9007199254740991.0 ||
            floor(budget->valuedouble) != budget->valuedouble) {
            ESP_LOGE(TAG, "Invalid authentication response");
            err = ESP_ERR_INVALID_RESPONSE;
        } else {
            *remaining_capsules = (int64_t)budget->valuedouble;
        }
    }
    cJSON_Delete(response);
    return err;
}

esp_err_t api_get_user_profile(const api_client_config_t *config, const char *card_identifier,
                               char *name, size_t size, bool *is_admin, int *http_status)
{
    if (http_status) *http_status = 0;
    if (!valid_config(config) || !user_auth_valid_card_identifier(card_identifier) ||
        !name || size == 0 || !is_admin) {
        ESP_LOGE(TAG, "Invalid profile request");
        return ESP_ERR_INVALID_ARG;
    }
    name[0] = '\0';
    *is_admin = false;
    cJSON *response = NULL;
    esp_err_t err = request_json(config, "/api/v1/users/me", "X-Card-Identifier",
                                 card_identifier, NULL, &response, http_status);
    if (err == ESP_OK) {
        const cJSON *user_name = cJSON_GetObjectItemCaseSensitive(response, "name");
        const cJSON *card = cJSON_GetObjectItemCaseSensitive(response, "cardIdentifier");
        const cJSON *admin = cJSON_GetObjectItemCaseSensitive(response, "isAdmin");
        if (!cJSON_IsObject(response) || !cJSON_IsString(user_name) || !*user_name->valuestring ||
            strlen(user_name->valuestring) >= size || !cJSON_IsString(card) ||
            strcmp(card->valuestring, card_identifier) != 0 || !cJSON_IsBool(admin)) {
            ESP_LOGE(TAG, "Invalid user profile response");
            err = ESP_ERR_INVALID_RESPONSE;
        } else {
            memcpy(name, user_name->valuestring, strlen(user_name->valuestring) + 1);
            *is_admin = cJSON_IsTrue(admin);
        }
    }
    cJSON_Delete(response);
    return err;
}
