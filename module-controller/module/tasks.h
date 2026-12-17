#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "peripherals/sensor.h"

void module_init(void);
esp_err_t dispenser_task_start(void);
bool dispenser_submit(uint32_t request_id);
sensor_snapshot_t measure_snapshot(void);
const char *measure_fault(sensor_snapshot_t sample);
void module_complete(uint32_t request_id, const char *fault, bool detected);

void measure_task(void *arg);
void dispenser_task(void *arg);
void self_test_task(void *arg);

esp_err_t module_status_init(void);
void module_status_task(void *arg);
