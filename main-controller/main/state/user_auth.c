#include "user_auth.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"

static const char *TAG = "user_auth";
static portMUX_TYPE auth_lock = portMUX_INITIALIZER_UNLOCKED;
static user_auth_snapshot_t current;

user_auth_snapshot_t user_auth_get(void)
{
    portENTER_CRITICAL(&auth_lock);
    user_auth_snapshot_t snapshot = current;
    portEXIT_CRITICAL(&auth_lock);
    return snapshot;
}

bool user_auth_valid_card_identifier(const char *card_identifier)
{
    if (!card_identifier || !*card_identifier || *card_identifier == ' ') return false;

    size_t length = 0;
    while (length < USER_AUTH_CARD_IDENTIFIER_SIZE && card_identifier[length] != '\0') {
        unsigned char c = (unsigned char)card_identifier[length];
        if (c < 0x20 || c == 0x7f) return false;
        ++length;
    }
    return length < USER_AUTH_CARD_IDENTIFIER_SIZE && card_identifier[length - 1] != ' ';
}

esp_err_t user_auth_set_session(const char *card_identifier, const char *name, int64_t remaining_capsules,
                                bool is_admin)
{
    if (!user_auth_valid_card_identifier(card_identifier) || !name || !*name ||
        strlen(name) >= USER_AUTH_NAME_SIZE || remaining_capsules < 0) {
        ESP_LOGE(TAG, "Invalid card identifier, name or budget");
        return ESP_ERR_INVALID_ARG;
    }

    portENTER_CRITICAL(&auth_lock);
    memset(&current, 0, sizeof(current));
    memcpy(current.card_identifier, card_identifier, strlen(card_identifier) + 1);
    memcpy(current.name, name, strlen(name) + 1);
    current.remaining_capsules = remaining_capsules;
    current.is_admin = is_admin;
    portEXIT_CRITICAL(&auth_lock);
    return ESP_OK;
}

void user_auth_clear(void)
{
    portENTER_CRITICAL(&auth_lock);
    memset(&current, 0, sizeof(current));
    portEXIT_CRITICAL(&auth_lock);
}
