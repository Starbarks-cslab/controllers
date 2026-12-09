#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "cJSON.h"

bool json_read_text(const cJSON *object, const char *name, const char **value, bool required);
bool json_read_nonnegative_number(const cJSON *object, const char *name, double *value);
bool json_read_nonnegative_integer(const cJSON *object, const char *name, int64_t *value);
