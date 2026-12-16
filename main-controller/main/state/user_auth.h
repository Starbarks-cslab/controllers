#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define USER_AUTH_CARD_IDENTIFIER_SIZE 256

typedef struct {
    char card_identifier[USER_AUTH_CARD_IDENTIFIER_SIZE];
    int64_t remaining_capsules;///< Session budget after confirmed dispenses
} user_auth_snapshot_t;

user_auth_snapshot_t user_auth_get(void);
bool user_auth_valid_card_identifier(const char *card_identifier);
esp_err_t user_auth_set_session(const char *card_identifier, int64_t remaining_capsules);
void user_auth_clear(void);
void user_auth_record_dispense(void);
