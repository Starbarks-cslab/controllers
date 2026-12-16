#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "esp_err.h"
#include "peripherals/sensor.h"

typedef struct {
    uint32_t request_id;
    sensor_snapshot_t before;
    int64_t armed_us;
    int64_t completed_us;
} dispense_command_t;

extern QueueHandle_t dispense_queue;
extern QueueHandle_t check_queue;

void peripherals_init(void);
bool peripherals_dispense(const dispense_command_t *command);
void sensors_update(sensor_frame_t frame);
sensor_snapshot_t sensors_snapshot(void);
const char *sensors_fault(sensor_snapshot_t sample);
void module_complete(uint32_t request_id, const char *fault, bool detected);

void sensors_task(void *arg);
void dispenser_task(void *arg);
void check_dispenser_task(void *arg);
void self_test_task(void *arg);

esp_err_t module_status_init(void);
void module_status_task(void *arg);
