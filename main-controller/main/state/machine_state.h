#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

typedef enum {
    MACHINE_BOOTING,
    MACHINE_IDLE,
    MACHINE_WORKING,
    MACHINE_MAINTENANCE,
    MACHINE_OUT_OF_SERVICE,
} machine_state_t;

#define MACHINE_STATE_REASON_SIZE 128

typedef struct {
    machine_state_t state;
    char reason[MACHINE_STATE_REASON_SIZE];
} machine_state_snapshot_t;

typedef enum {
    MACHINE_EVENT_BOOT_COMPLETE,
    MACHINE_EVENT_WORK_STARTED,
    MACHINE_EVENT_WORK_FINISHED,
    MACHINE_EVENT_MAINTENANCE_REQUESTED,
} machine_event_t;

typedef struct {
    bool failure;
    bool recovery;
    machine_event_t event;
    char reason[MACHINE_STATE_REASON_SIZE];
} machine_state_message_t;

extern QueueHandle_t machine_state_queue;

void machine_state_task(void *arg);
machine_state_snapshot_t machine_state_get(void);
esp_err_t machine_state_send_event(machine_event_t event);
esp_err_t machine_state_report_failure(const char *reason);
esp_err_t machine_state_report_recovery(const char *reason);
const char *machine_state_name(machine_state_t state);
