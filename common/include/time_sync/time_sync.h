#pragma once

#include <stddef.h>

#include "esp_err.h"

esp_err_t time_sync_init(void);
esp_err_t time_sync_utc(char *buffer, size_t size);
