#include "machine_state.h"
#include "menu_index.h"

#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "wifi/wifi.h"

static const char *TAG = "machine_state";
static portMUX_TYPE state_lock = portMUX_INITIALIZER_UNLOCKED;
#define MAX_MACHINE_FAILURES 8
static char failures[MAX_MACHINE_FAILURES][MACHINE_STATE_REASON_SIZE];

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

bool machine_state_has_failure(const char *reason)
{
    bool found = false;
    if (!reason || !*reason) return false;
    portENTER_CRITICAL(&state_lock);
    for (size_t i = 0; i < MAX_MACHINE_FAILURES; ++i) {
        if (strcmp(failures[i], reason) == 0) {
            found = true;
            break;
        }
    }
    portEXIT_CRITICAL(&state_lock);
    return found;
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
        case MACHINE_PHASE_ADMIN_MENU: return "ADMIN MENU";
        case MACHINE_PHASE_REFILL: return "REFILL";
        case MACHINE_PHASE_DIAGNOSIS: return "DIAGNOSIS";
        case MACHINE_PHASE_CHECKING_BUDGET: return "CHECKING BUDGET";
        default: return "??";
    }
}

void machine_state_set_phase(machine_phase_t phase, const char *message)
{
    portENTER_CRITICAL(&state_lock);
    machine_phase_t previous = current.phase;
    current.phase = phase;
    /* The dispensing screen still shows the selected capsule. */
    if (phase != MACHINE_PHASE_CHECKING_BUDGET && phase != MACHINE_PHASE_DISPENSING) {
        current.selected_index = 0;
    }
    current.message[0] = '\0';
    if (message) strlcpy(current.message, message, sizeof(current.message));
    portEXIT_CRITICAL(&state_lock);
    ESP_LOGI(TAG, "%s -> %s%s%s", machine_phase_name(previous), machine_phase_name(phase),
             message ? ": " : "", message ? message : "");
}

void machine_state_move(int32_t steps, size_t count)
{
    if (count == 0) {
        ESP_LOGW(TAG, "Cannot move selection: no items");
        return;
    }
    if (count > (size_t)INT16_MAX + 1) {
        ESP_LOGE(TAG, "Cannot move selection: too many items");
        return;
    }
    portENTER_CRITICAL(&state_lock);
    if (current.phase == MACHINE_PHASE_SELECTION || current.phase == MACHINE_PHASE_ADMIN_MENU) {
        current.selected_index = menu_index_move(current.selected_index, steps, count);
    } else if (current.phase == MACHINE_PHASE_CHECKING_BUDGET) {
        int64_t index = (int64_t)current.selected_index + steps;
        if (index >= (int64_t)count) index = (int64_t)count - 1;
        if (index < 0) index = 0;
        current.selected_index = (int16_t)index;
    }
    portEXIT_CRITICAL(&state_lock);
}

void machine_state_clear_message(void)
{
    portENTER_CRITICAL(&state_lock);
    current.message[0] = '\0';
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
            if (next.state != MACHINE_OUT_OF_SERVICE) {
                recovery_state = next.state == MACHINE_WORKING ? MACHINE_IDLE : next.state;
            }
            portENTER_CRITICAL(&state_lock);
            size_t index = 0;
            while (index < MAX_MACHINE_FAILURES && failures[index][0] &&
                   strcmp(failures[index], message.reason) != 0) ++index;
            if (index < MAX_MACHINE_FAILURES) {
                strlcpy(failures[index], message.reason, sizeof(failures[index]));
            }
            portEXIT_CRITICAL(&state_lock);
            if (index == MAX_MACHINE_FAILURES) {
                ESP_LOGE(TAG, "Cannot track another failure: %s", message.reason);
                abort();
            }
        } else if (message.recovery) {
            if (strcmp(message.reason, WIFI_DISCONNECTED_REASON) == 0 && !wifi_is_connected())
                continue;
            portENTER_CRITICAL(&state_lock);
            size_t index = 0;
            while (index < MAX_MACHINE_FAILURES &&
                   strcmp(failures[index], message.reason) != 0) ++index;
            if (index < MAX_MACHINE_FAILURES) {
                for (size_t i = index; i + 1 < MAX_MACHINE_FAILURES; ++i) {
                    memcpy(failures[i], failures[i + 1], sizeof(failures[i]));
                }
                failures[MAX_MACHINE_FAILURES - 1][0] = '\0';
            }
            portEXIT_CRITICAL(&state_lock);
            if (index == MAX_MACHINE_FAILURES) continue;
            if (strcmp(message.reason, MACHINE_SERVER_ERROR_REASON) == 0) {
                machine_state_set_phase(MACHINE_PHASE_LOGIN, "Budget service was unavailable; please try again");
            }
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

        if (failures[0][0]) {
            next.state = MACHINE_OUT_OF_SERVICE;
            strlcpy(next.reason, failures[0], sizeof(next.reason));
        } else if (next.state == MACHINE_OUT_OF_SERVICE) {
            next.state = recovery_state;
            next.reason[0] = '\0';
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
