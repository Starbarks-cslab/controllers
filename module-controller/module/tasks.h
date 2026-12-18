#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "peripherals/sensor.h"

esp_err_t dispenser_task_start(void);
bool dispenser_submit(uint32_t request_id);
sensor_snapshot_t measure_snapshot(void);
const char *measure_fault(sensor_snapshot_t sample);

void measure_task(void *arg);

void module_status_task(void *arg);
