#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/* A request to dispense one capsule, as received from the main controller. */
typedef struct {
    uint32_t request_id;
} dispense_command_t;

/* Queues, created in app_main before any task starts. */
extern QueueHandle_t dispense_queue; /* dispense_command_t -> C3-02 */
extern QueueHandle_t check_queue;    /* dispense_command_t -> C3-03 */

void sensors_task(void *arg);         /* C3-01 */
void dispenser_task(void *arg);       /* C3-02 */
void check_dispenser_task(void *arg); /* C3-03 */
void self_test_task(void *arg);       /* C3-04 */
