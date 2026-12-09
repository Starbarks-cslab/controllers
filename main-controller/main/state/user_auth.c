#include "user_auth.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "user_auth";
static portMUX_TYPE auth_lock = portMUX_INITIALIZER_UNLOCKED;
static user_auth_snapshot_t current = { .card_identifier = "DEMO-USER-ADMIN" };

user_auth_snapshot_t user_auth_get(void)
{
    portENTER_CRITICAL(&auth_lock);
    user_auth_snapshot_t snapshot = current;
    portEXIT_CRITICAL(&auth_lock);
    return snapshot;
}

esp_err_t user_auth_set_card_identifier(const char *card_identifier)
{
    if (card_identifier == NULL || card_identifier[0] == '\0') {
        ESP_LOGE(TAG, "Card identifier is required");
        return ESP_ERR_INVALID_ARG;
    }

    size_t length = 0;
    while (length < USER_AUTH_CARD_IDENTIFIER_SIZE && card_identifier[length] != '\0')
        ++length;

    if (length == USER_AUTH_CARD_IDENTIFIER_SIZE) {
        ESP_LOGE(TAG, "Card identifier is too long");
        return ESP_ERR_INVALID_ARG;
    }

    portENTER_CRITICAL(&auth_lock);
    memset(&current, 0, sizeof(current));
    memcpy(current.card_identifier, card_identifier, length + 1);
    portEXIT_CRITICAL(&auth_lock);
    return ESP_OK;
}

void user_auth_clear(void)
{
    portENTER_CRITICAL(&auth_lock);
    memset(&current, 0, sizeof(current));
    portEXIT_CRITICAL(&auth_lock);
}
