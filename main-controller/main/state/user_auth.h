#pragma once

#include "esp_err.h"

#define USER_AUTH_CARD_IDENTIFIER_SIZE 256

typedef struct {
    char card_identifier[USER_AUTH_CARD_IDENTIFIER_SIZE];
} user_auth_snapshot_t;

/* A card identifier is not proof of authentication. */
user_auth_snapshot_t user_auth_get(void);
esp_err_t user_auth_set_card_identifier(const char *card_identifier);
void user_auth_clear(void);
