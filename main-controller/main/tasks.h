#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "input_driver.h"
#include "ble/module_status.h"

extern QueueHandle_t user_input_queue;
extern QueueHandle_t data_queue;
extern QueueHandle_t module_queue;

void user_input_task(void *arg);
void data_dispatcher_task(void *arg);
void module_receiver_task(void *arg);
void status_logging_task(void *arg);
void self_test_task(void *arg);
