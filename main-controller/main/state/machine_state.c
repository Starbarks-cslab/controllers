#include "machine_state.h"

#include <string.h>

#include "esp_log.h"
#include "machine_identity.h"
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

void machine_state_task(void *arg)
{
    (void)arg;
    machine_state_message_t message;
    machine_state_t recovery_state = MACHINE_BOOTING;
    bool identity_failure = false;
    for (;;) {

        if (xQueueReceive(machine_state_queue, &message, portMAX_DELAY) != pdTRUE) {
            continue;
        }

        machine_state_snapshot_t next = machine_state_get();
        bool accepted = true;
        if (message.failure) {
            bool wifi_failure = strcmp(message.reason, WIFI_DISCONNECTED_REASON) == 0;
            bool identity_failed = strcmp(message.reason, MACHINE_IDENTITY_FAILURE_REASON) == 0;
            
            if (wifi_failure && wifi_is_connected())
                continue;
            
            if (identity_failed) 
                identity_failure = true;
            
            if (next.state == MACHINE_OUT_OF_SERVICE) {
                if (wifi_failure ||
                    (strcmp(next.reason, WIFI_DISCONNECTED_REASON) != 0 &&
                     (identity_failed || strcmp(next.reason, MACHINE_IDENTITY_FAILURE_REASON) != 0)))
                    continue;
            } else {
                recovery_state = next.state == MACHINE_WORKING ? MACHINE_IDLE : next.state;
            }
            next.state = MACHINE_OUT_OF_SERVICE;
            memcpy(next.reason, message.reason, sizeof(next.reason));
            
        } else if (message.recovery) {
            bool identity_recovered = strcmp(message.reason, MACHINE_IDENTITY_FAILURE_REASON) == 0;
            if (identity_recovered) {
                if (!wifi_is_connected()) continue;
                identity_failure = false;
            }
            if (next.state != MACHINE_OUT_OF_SERVICE || strcmp(next.reason, message.reason) != 0 ||
                !wifi_is_connected())
                continue;
            if (identity_failure) {
                strcpy(next.reason, MACHINE_IDENTITY_FAILURE_REASON);
            } else {
                next.state = recovery_state;
                next.reason[0] = '\0';
            }
        } else {
            switch (message.event) {
            case MACHINE_EVENT_BOOT_COMPLETE:
                if (next.state == MACHINE_BOOTING) next.state = MACHINE_IDLE;
                else if (next.state == MACHINE_OUT_OF_SERVICE && recovery_state == MACHINE_BOOTING)
                    recovery_state = MACHINE_IDLE;
                else accepted = false;
                break;
            case MACHINE_EVENT_WORK_STARTED:
                if (next.state == MACHINE_IDLE) next.state = MACHINE_WORKING;
                else accepted = false;
                break;
            case MACHINE_EVENT_WORK_FINISHED:
                if (next.state == MACHINE_WORKING) next.state = MACHINE_IDLE;
                else accepted = false;
                break;
            case MACHINE_EVENT_MAINTENANCE_REQUESTED:
                if (next.state == MACHINE_IDLE) next.state = MACHINE_MAINTENANCE;
                else accepted = false;
                break;
            default:
                accepted = false;
                break;
            }
        }

        if (!accepted) {
            ESP_LOGW(TAG, "Rejected event %d in state %s", (int)message.event, machine_state_name(next.state));
            continue;
        }

        portENTER_CRITICAL(&state_lock);
        current = next;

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
