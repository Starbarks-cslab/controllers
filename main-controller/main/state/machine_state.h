#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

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
#define MACHINE_STATE_MESSAGE_SIZE 128
#define MACHINE_BLE_FAILURE_REASON "BLE scan unavailable"
#define MACHINE_SERVER_ERROR_REASON "Budget service unavailable"

typedef enum {
    MACHINE_PHASE_LOGIN,
    MACHINE_PHASE_LOADING,
    MACHINE_PHASE_SELECTION,
    MACHINE_PHASE_DISPENSING,
    MACHINE_PHASE_ADMIN_MENU,
    MACHINE_PHASE_REFILL,
    MACHINE_PHASE_DIAGNOSIS,
    MACHINE_PHASE_CHECKING_BUDGET,
} machine_phase_t;

typedef enum {
    MACHINE_ADMIN_CAPSULES,
    MACHINE_ADMIN_REFILL,
    MACHINE_ADMIN_DIAGNOSIS,
    MACHINE_ADMIN_OPTION_COUNT,
} machine_admin_option_t;

typedef struct {
    machine_state_t state;
    char reason[MACHINE_STATE_REASON_SIZE]; /* OUT_OF_SERVICE only */
    machine_phase_t phase;
    int16_t selected_index; /* SELECTION, kept in CHECKING_BUDGET and DISPENSING */
    char message[MACHINE_STATE_MESSAGE_SIZE];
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
bool machine_state_has_failure(const char *reason);
const char *machine_state_name(machine_state_t state);

void machine_state_set_phase(machine_phase_t phase, const char *message);
void machine_state_move(int32_t steps, size_t count);
void machine_state_clear_message(void);
const char *machine_phase_name(machine_phase_t phase);
