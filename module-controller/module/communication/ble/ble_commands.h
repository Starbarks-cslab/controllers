#pragma once

#include "esp_err.h"

struct os_mbuf;

esp_err_t ble_command_task_start(void);
int ble_commands_write(struct os_mbuf *data);
