#pragma once

#include "esp_err.h"
#include "input_driver.h"

/* Starts the task that presents CONFIG_MACHINE_DEMO_CARD on the login screen. */
esp_err_t demo_login_start(QueueHandle_t queue);
