/* REST client for the communication test. */

#include <stdio.h>
#include <string.h>

#include "esp_crt_bundle.h"
#include "esp_http_client.h"
#include "esp_log.h"

#include "comm_internal.h"

static const char *TAG = "comm_http";

static comm_http_counters_t counters;

typedef struct {
    char *data;
    size_t size;
    size_t length;
} response_buffer_t;

static esp_err_t on_http_event(esp_http_client_event_t *event)
{
    response_buffer_t *buffer = event->user_data;

    if (event->event_id == HTTP_EVENT_ON_DATA && buffer->size > 0) {
        size_t room = buffer->size - 1 - buffer->length;
        size_t count = (size_t)event->data_len < room ? (size_t)event->data_len : room;
        memcpy(buffer->data + buffer->length, event->data, count);
        buffer->length += count;
        buffer->data[buffer->length] = '\0';
    }
    return ESP_OK;
}

bool comm_http_enabled(void)
{
    return CONFIG_COMM_TEST_HTTP_URL[0] != '\0';
}

int comm_http_request(const char *method, const char *path, const char *card,
                      const char *body, char *response, size_t response_size)
{
    char url[256];
    snprintf(url, sizeof(url), "%s%s", CONFIG_COMM_TEST_HTTP_URL, path);

    response_buffer_t buffer = {.data = response, .size = response_size};
    if (response_size > 0) {
        response[0] = '\0';
    }

    esp_http_client_config_t config = {
        .url = url,
        .timeout_ms = 5000,
        .event_handler = on_http_event,
        .user_data = &buffer,
    };
    if (strncmp(url, "https://", 8) == 0) {
        config.crt_bundle_attach = esp_crt_bundle_attach;
    }

    esp_http_client_handle_t client = esp_http_client_init(&config);
    if (client == NULL) {
        counters.failed++;
        return -1;
    }
    esp_http_client_set_method(client, strcmp(method, "POST") == 0 ? HTTP_METHOD_POST : HTTP_METHOD_GET);
    if (card != NULL) {
        esp_http_client_set_header(client, "X-Card-Identifier", card);
    }
    if (body != NULL) {
        esp_http_client_set_header(client, "Content-Type", "application/json");
        esp_http_client_set_post_field(client, body, (int)strlen(body));
    }

    int status = -1;
    const esp_err_t err = esp_http_client_perform(client);
    if (err == ESP_OK) {
        status = esp_http_client_get_status_code(client);
    } else {
        ESP_LOGE(TAG, "%s %s: no answer (%s)", method, path, esp_err_to_name(err));
    }
    esp_http_client_cleanup(client);

    if (status >= 200 && status < 300) {
        counters.ok++;
    } else {
        counters.failed++;
    }
    return status;
}

comm_http_counters_t comm_http_counters(void)
{
    return counters;
}
