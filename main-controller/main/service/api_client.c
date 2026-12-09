#include "api_client.h"

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_http_client.h"
#include "esp_log.h"

#define API_MAX_BASE_URL_LENGTH 512
#define API_MAX_DEVICE_ID_LENGTH 256
#define API_MAX_RESPONSE_SIZE (32 * 1024)
#define API_TIMEOUT_MS 10000

static const char *TAG = "api_client";

typedef struct {
    char *data;
    size_t length;
    bool overflow;
} response_buffer_t;

static esp_err_t receive_response(esp_http_client_event_t *event)
{
    response_buffer_t *buffer = event->user_data;
    if (event->event_id != HTTP_EVENT_ON_DATA || event->data_len <= 0) {
        return ESP_OK;
    }

    size_t length = (size_t)event->data_len;
    if (length > API_MAX_RESPONSE_SIZE - buffer->length) {
        buffer->overflow = true;
        return ESP_FAIL;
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

static esp_err_t request_json(const api_client_config_t *config, const char *path,
                              bool authenticated, const char *request_body,
                              cJSON **response, int *http_status)
{
    size_t base_length = strlen(config->base_url);
    while (base_length > 0 && config->base_url[base_length - 1] == '/') {
        --base_length;
    }
    size_t url_size = base_length + strlen(path) + 1;
    char *url = malloc(url_size);
    char *body = malloc(API_MAX_RESPONSE_SIZE + 1);
    if (!url || !body) {
        free(url);
        free(body);
        return ESP_ERR_NO_MEM;
    }
    snprintf(url, url_size, "%.*s%s", (int)base_length, config->base_url, path);
    body[0] = '\0';
    response_buffer_t buffer = {.data = body};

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
        free(url);
        free(body);
        return ESP_ERR_NO_MEM;
    }

    esp_err_t err = ESP_OK;
    if (authenticated) {
        err = esp_http_client_set_header(client, "X-Device-Key", config->device_key);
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
        } else if (err == ESP_OK && (status < 200 || status >= 300)) {
            ESP_LOGE(TAG, "HTTP request failed with status %d", status);
            err = ESP_FAIL;
        }
    }
    if (err == ESP_OK && memchr(body, '\0', buffer.length)) {
        ESP_LOGE(TAG, "Response contains an embedded NUL");
        err = ESP_ERR_INVALID_RESPONSE;
    }
    if (err == ESP_OK) {
        *response = cJSON_ParseWithOpts(body, NULL, 1);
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
    free(body);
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
    esp_err_t err = request_json(config, path, true, NULL, response, http_status);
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

    esp_err_t err = request_json(config, "/api/v1/flavors", false, NULL, response, http_status);
    if (err == ESP_OK && (!cJSON_IsObject(*response) || !cJSON_IsArray(cJSON_GetObjectItemCaseSensitive(*response, "items")))) {
        ESP_LOGE(TAG, "Invalid flavors response");
        cJSON_Delete(*response);
        *response = NULL;
        return ESP_ERR_INVALID_RESPONSE;
    }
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
    esp_err_t err = request_json(config, path, true, json, &response, http_status);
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
