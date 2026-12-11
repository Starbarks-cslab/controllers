#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_err.h"

typedef struct {
    uint32_t request_id;
} dispense_command_t;

extern QueueHandle_t dispense_queue;
extern QueueHandle_t check_queue;

void sensors_task(void *arg);
void dispenser_task(void *arg);
void check_dispenser_task(void *arg);
void self_test_task(void *arg);

esp_err_t module_status_init(void);
void module_status_task(void *arg);
