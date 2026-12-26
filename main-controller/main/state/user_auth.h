#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"

#define USER_AUTH_CARD_IDENTIFIER_SIZE 256
#define USER_AUTH_NAME_SIZE 256

typedef struct {
    char card_identifier[USER_AUTH_CARD_IDENTIFIER_SIZE];
    char name[USER_AUTH_NAME_SIZE];
    int64_t remaining_capsules;///< Budget at authentication
    bool is_admin;
} user_auth_snapshot_t;

user_auth_snapshot_t user_auth_get(void);
bool user_auth_valid_card_identifier(const char *card_identifier);
esp_err_t user_auth_set_session(const char *card_identifier, const char *name, int64_t remaining_capsules,
                                bool is_admin);
void user_auth_clear(void);
