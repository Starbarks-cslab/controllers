#include "machine_state.h"

#include <string.h>

#include "esp_log.h"
#include "wifi/wifi.h"

static const char *TAG = "machine_state";
static portMUX_TYPE state_lock = portMUX_INITIALIZER_UNLOCKED;

static machine_state_snapshot_t current = {
    .state = MACHINE_BOOTING,
};

machine_state_snapshot_t machine_state_get(void)
{
    portENTER_CRITICAL(&state_lock);
    machine_state_snapshot_t snapshot = current;
    portEXIT_CRITICAL(&state_lock);
    return snapshot;
}

const char* machine_state_name(machine_state_t state)
{
    switch (state) {
        case MACHINE_BOOTING: return "booting";
        case MACHINE_IDLE: return "idle";
        case MACHINE_WORKING: return "working";
        case MACHINE_MAINTENANCE: return "maintenance";
        case MACHINE_OUT_OF_SERVICE: return "out of service";
        default: return "??";
    }
}

const char *machine_phase_name(machine_phase_t phase)
{
    switch (phase) {
        case MACHINE_PHASE_LOGIN: return "LOGIN";
        case MACHINE_PHASE_LOADING: return "LOADING";
        case MACHINE_PHASE_SELECTION: return "SELECTION";
        case MACHINE_PHASE_DISPENSING: return "DISPENSING";
        default: return "??";
    }
}

void machine_state_set_phase(machine_phase_t phase, const char *message)
{
    portENTER_CRITICAL(&state_lock);
    machine_phase_t previous = current.phase;
    current.phase = phase;
    current.selected_index = 0;
    current.message[0] = '\0';
    if (message) strlcpy(current.message, message, sizeof(current.message));
    portEXIT_CRITICAL(&state_lock);
    ESP_LOGI(TAG, "%s -> %s%s%s", machine_phase_name(previous), machine_phase_name(phase),
             message ? ": " : "", message ? message : "");
}

void machine_state_move(int32_t steps, size_t count)
{
    portENTER_CRITICAL(&state_lock);
    int64_t index = (int64_t)current.selected_index + steps;
    if (index >= (int64_t)count) index = (int64_t)count - 1;
    if (index < 0) index = 0;
    if (current.phase == MACHINE_PHASE_SELECTION) current.selected_index = (int16_t)index;
    portEXIT_CRITICAL(&state_lock);
}

void machine_state_task(void *arg)
{
    (void)arg;
    machine_state_message_t message;
    machine_state_t recovery_state = MACHINE_BOOTING;
    for (;;) {

        if (xQueueReceive(machine_state_queue, &message, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        machine_state_snapshot_t next = machine_state_get();
        if (message.failure) {
            bool wifi_failure = strcmp(message.reason, WIFI_DISCONNECTED_REASON) == 0;
            
            if (wifi_failure && wifi_is_connected())
                continue;
            
            if (next.state == MACHINE_OUT_OF_SERVICE) {
                if (wifi_failure || strcmp(next.reason, WIFI_DISCONNECTED_REASON) != 0)
                    continue;
            } else {
                recovery_state = next.state == MACHINE_WORKING ? MACHINE_IDLE : next.state;
            }
            next.state = MACHINE_OUT_OF_SERVICE;
            memcpy(next.reason, message.reason, sizeof(next.reason));
            
        } else if (message.recovery) {
            if (next.state != MACHINE_OUT_OF_SERVICE || strcmp(next.reason, message.reason) != 0 ||
                !wifi_is_connected())
                continue;
            next.state = recovery_state;
            next.reason[0] = '\0';
        } else {
            machine_state_t target;
            switch (message.event) {
            case MACHINE_EVENT_BOOT_COMPLETE:
            case MACHINE_EVENT_WORK_FINISHED:
                target = MACHINE_IDLE;
                break;
            case MACHINE_EVENT_WORK_STARTED:
                target = MACHINE_WORKING;
                break;
            case MACHINE_EVENT_MAINTENANCE_REQUESTED:
                target = MACHINE_MAINTENANCE;
                break;
            default:
                ESP_LOGW(TAG, "Unknown machine event %d", (int)message.event);
                continue;
            }
            if (next.state == MACHINE_OUT_OF_SERVICE) {
                recovery_state = target;
            } else {
                next.state = target;
            }
        }

        /* The user flow is written concurrently; only touch what this task owns. */
        portENTER_CRITICAL(&state_lock);
        current.state = next.state;
        memcpy(current.reason, next.reason, sizeof(current.reason));
        portEXIT_CRITICAL(&state_lock);
        ESP_LOGI(TAG, "state=%s reason=%s", machine_state_name(next.state), next.reason[0] ? next.reason : "none");
    }
}

static esp_err_t send_message(const machine_state_message_t *message)
{
    if (machine_state_queue == NULL) return ESP_ERR_INVALID_STATE;
    return xQueueSend(machine_state_queue, message, portMAX_DELAY) == pdTRUE ? ESP_OK : ESP_FAIL;
}

esp_err_t machine_state_send_event(machine_event_t event)
{
    if (event < MACHINE_EVENT_BOOT_COMPLETE || event > MACHINE_EVENT_MAINTENANCE_REQUESTED) {
        return ESP_ERR_INVALID_ARG;
    }
    const machine_state_message_t message = {.event = event};
    return send_message(&message);
}

esp_err_t machine_state_report_failure(const char *reason)
{
    if (reason == NULL || reason[0] == '\0' || strlen(reason) >= MACHINE_STATE_REASON_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }
    machine_state_message_t message = {.failure = true};
    memcpy(message.reason, reason, strlen(reason) + 1);
    return send_message(&message);
}

esp_err_t machine_state_report_recovery(const char *reason)
{
    if (reason == NULL || reason[0] == '\0' || strlen(reason) >= MACHINE_STATE_REASON_SIZE) {
        return ESP_ERR_INVALID_ARG;
    }
    machine_state_message_t message = {.recovery = true};
    memcpy(message.reason, reason, strlen(reason) + 1);
    return send_message(&message);
}
