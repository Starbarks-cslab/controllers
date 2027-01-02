/**
 * @brief User Input task for handling NFC card reader, rotary encoder, OK and CANCEL buttons.
 * @file user_input.c
 */    

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_log.h"
#include "esp_random.h"

#include "ble/ble.h"
#include "ble/module_status.h"
#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "service/service.h"
#include "tasks.h"

static const char *TAG = "S3-01 user_input";

static size_t module_count(void);

/* Ends the session; the message stays on the login screen until the next card. */
static void fail_with_message(const char *message)
{
    ESP_LOGW(TAG, "%s", message);
    user_auth_clear();
    machine_state_set_phase(MACHINE_PHASE_LOGIN, message);
}

static void fail(const char *description, esp_err_t err, int status)
{
    char message[MACHINE_STATE_MESSAGE_SIZE];
    int length;
    if (status != 0) {
        length = snprintf(message, sizeof(message), "%s: %s (HTTP %d)", description, esp_err_to_name(err), status);
    } else {
        length = snprintf(message, sizeof(message), "%s: %s", description, esp_err_to_name(err));
    }
    fail_with_message(length < 0 || (size_t)length >= sizeof(message) ? description : message);
}

static void fail_budget(esp_err_t err, int status)
{
    if (status == 401 || status == 403) {
        fail("Card authentication failed", err, status);
        return;
    }
    fail("Budget service unavailable", err, status);
    esp_err_t state_err = machine_state_report_failure(MACHINE_SERVER_ERROR_REASON);
    if (state_err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot report budget service failure: %s", esp_err_to_name(state_err));
        abort();
    }
}

static bool machine_accepts_input(void)
{
    machine_state_t state = machine_state_get().state;
    return state == MACHINE_IDLE || state == MACHINE_WORKING;
}

static bool modules_available_for_selection(char *message, size_t size, size_t *count)
{
    const machine_snapshot_t *identity = machine_identity_acquire();
    bool ready = false;
    if (!identity) {
        snprintf(message, size, "Machine configuration unavailable");
    } else if (identity->module_count == 0) {
        snprintf(message, size, "No modules configured");
    } else if (identity->module_count > (size_t)INT16_MAX + 1) {
        snprintf(message, size, "Too many modules configured");
    } else {
        ready = true;
        *count = identity->module_count;
    }
    machine_identity_release();
    return ready;
}

static void login(const char *card_identifier)
{
    user_auth_clear();
    machine_state_set_phase(MACHINE_PHASE_LOADING, "Checking card");

    int status = 0;
    int64_t remaining_capsules;
    esp_err_t err = authenticate_card(card_identifier, &remaining_capsules, &status);
    if (err != ESP_OK) {
        fail_budget(err, status);
        return;
    }
    char name[USER_AUTH_NAME_SIZE];
    bool is_admin;
    machine_state_set_phase(MACHINE_PHASE_LOADING, "Loading user profile");
    err = get_user_profile(card_identifier, name, sizeof(name), &is_admin, &status);
    if (err != ESP_OK) {
        fail("User profile unavailable", err, status);
        return;
    }
    if (is_admin) {
        err = user_auth_set_session(card_identifier, name, remaining_capsules, true);
        if (err != ESP_OK) {
            fail("Could not establish administrator session", err, 0);
            return;
        }
        machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, NULL);
        ESP_LOGI(TAG, "Administrator session established");
        return;
    }
    if (remaining_capsules <= 0) {
        fail_with_message("No capsules remaining");
        return;
    }

    machine_state_set_phase(MACHINE_PHASE_LOADING, "Loading modules");
    status = 0;
    err = machine_identity_refresh(&status);
    if (err != ESP_OK) {
        fail("Identity refresh failed", err, status);
        return;
    }
    if (!machine_accepts_input()) {
        ESP_LOGW(TAG, "Discarding authentication while machine is %s", machine_state_name(machine_state_get().state));
        machine_state_set_phase(MACHINE_PHASE_LOGIN, NULL);
        return;
    }

    char message[MACHINE_STATE_MESSAGE_SIZE];
    size_t count;
    if (!modules_available_for_selection(message, sizeof(message), &count)) {
        fail_with_message(message);
        return;
    }
    err = user_auth_set_session(card_identifier, name, remaining_capsules, false);
    if (err != ESP_OK) {
        fail("Could not establish user session", err, 0);
        return;
    }
    machine_state_set_phase(MACHINE_PHASE_SELECTION, NULL);
    ESP_LOGI(TAG, "User session established");
}

static void dispense_selected(const char *module_id, const char *flavor_id, const char *card)
{
    static uint32_t next_id;
    if (!next_id) next_id = esp_random();
    if (++next_id == 0) ++next_id;
    const uint32_t id = next_id;
    if (ble_dispense(module_id, id) != ESP_OK) {
        fail_with_message("Module busy or unavailable");
        return;
    }
    machine_state_set_phase(MACHINE_PHASE_DISPENSING, "Dispensing");
    ESP_LOGI(TAG, "Dispense module=%s request=%" PRIu32, module_id, id);
    char reason[96] = {0};
    esp_err_t err;
    do {
        vTaskDelay(pdMS_TO_TICKS(100));
        err = ble_dispense_result(id, reason, sizeof(reason));
    } while (err == ESP_ERR_NOT_FINISHED);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Dispense request=%" PRIu32 ": %s", id, reason);
        fail_with_message(err == ESP_ERR_TIMEOUT ? "Dispense outcome unknown; check dispenser" :
                          reason[0] ? reason : "Dispense failed");
        return;
    }

    err = report_dispense_success(module_id, flavor_id, card);
    user_auth_clear();
    machine_state_set_phase(MACHINE_PHASE_LOGIN, err == ESP_OK
        ? "Capsule dispensed" : "Dispensed; event delivery uncertain");
}

static void request_dispense(int16_t selected_index)
{
    const user_auth_snapshot_t auth = user_auth_get();
    const machine_snapshot_t *identity = machine_identity_acquire();
    char *module_id = NULL;
    char *flavor_id = NULL;
    const char *unavailable = NULL;
    if (identity && selected_index >= 0 && (size_t)selected_index < identity->module_count) {
        const machine_module_t *module = &identity->modules[selected_index];
        unavailable = machine_module_unavailable_reason(module);
        if (!unavailable) {
            module_id = strdup(module->module_id);
            flavor_id = strdup(module->flavor_id);
        }
    }
    machine_identity_release();
    if (unavailable) {
        machine_state_set_phase(MACHINE_PHASE_SELECTION, unavailable);
        machine_state_move(selected_index, module_count());
        ESP_LOGW(TAG, "Selected capsule unavailable: %s", unavailable);
        return;
    }
    if (!module_id || !flavor_id) {
        free(module_id);
        free(flavor_id);
        fail_with_message("Cannot access selected module");
        return;
    }

    machine_state_set_phase(MACHINE_PHASE_CHECKING_BUDGET, "Checking budget");
    int status = 0;
    int64_t remaining_capsules;
    esp_err_t err = authenticate_card(auth.card_identifier, &remaining_capsules, &status);
    if (err != ESP_OK) {
        fail_budget(err, status);
    } else if (remaining_capsules <= 0) {
        fail_with_message("No capsules remaining");
    } else if (!machine_accepts_input()) {
        fail_with_message("Machine unavailable");
    } else {
        status = 0;
        err = machine_identity_refresh(&status);
        if (err != ESP_OK) {
            fail("Stock refresh failed", err, status);
        } else if (!machine_accepts_input()) {
            fail_with_message("Machine unavailable");
        } else {
            bool found = false;
            size_t index = 0;
            const char *reason = NULL;
            identity = machine_identity_acquire();
            if (identity) {
                for (size_t i = 0; i < identity->module_count; ++i) {
                    const machine_module_t *module = &identity->modules[i];
                    if (strcmp(module->module_id, module_id) == 0 &&
                        strcmp(module->flavor_id, flavor_id) == 0) {
                        found = true;
                        reason = machine_module_unavailable_reason(module);
                        index = i;
                        break;
                    }
                }
            }
            machine_identity_release();
            if (!found || reason || index > INT16_MAX) {
                const char *message = !found ? "Selection is no longer available" :
                    reason ? reason : "Selection is no longer available";
                machine_state_set_phase(MACHINE_PHASE_SELECTION, message);
                if (found && index <= INT16_MAX) machine_state_move((int32_t)index, module_count());
                ESP_LOGW(TAG, "%s", message);
            } else {
                /* The refresh may have reordered the modules. */
                machine_state_move((int32_t)index - selected_index, module_count());
                dispense_selected(module_id, flavor_id, auth.card_identifier);
            }
        }
    }
    free(module_id);
    free(flavor_id);
}

static size_t module_count(void)
{
    const machine_snapshot_t *identity = machine_identity_acquire();
    size_t count = identity ? identity->module_count : 0;
    machine_identity_release();
    return count;
}

static void admin_capsules(void)
{
    if (!machine_accepts_input()) {
        ESP_LOGW(TAG, "Cannot select capsules while the machine is unavailable");
        machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, "Machine unavailable; use Diagnosis");
        return;
    }
    machine_state_set_phase(MACHINE_PHASE_LOADING, "Loading modules");
    int status = 0;
    esp_err_t err = machine_identity_refresh(&status);
    char message[MACHINE_STATE_MESSAGE_SIZE];
    size_t count;
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Cannot load capsules: %s (HTTP %d)", esp_err_to_name(err), status);
        machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, "Modules unavailable; use Diagnosis");
    } else if (!machine_accepts_input()) {
        ESP_LOGW(TAG, "Machine became unavailable while loading capsules");
        machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, "Machine unavailable; use Diagnosis");
    } else if (!modules_available_for_selection(message, sizeof(message), &count)) {
        ESP_LOGW(TAG, "%s", message);
        machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, message);
    } else {
        machine_state_set_phase(MACHINE_PHASE_SELECTION, NULL);
    }
}

static bool admin_phase(machine_phase_t phase)
{
    return phase == MACHINE_PHASE_ADMIN_MENU || phase == MACHINE_PHASE_REFILL ||
           phase == MACHINE_PHASE_DIAGNOSIS;
}

static void admin_input(const machine_state_snapshot_t *machine, const input_event_t *event)
{
    const user_auth_snapshot_t auth = user_auth_get();
    if (!auth.is_admin || !auth.card_identifier[0]) {
        fail_with_message("Administrator access required");
        return;
    }
    if (machine->phase == MACHINE_PHASE_REFILL || machine->phase == MACHINE_PHASE_DIAGNOSIS) {
        if (event->kind == INPUT_CANCEL || event->kind == INPUT_OK) {
            const machine_admin_option_t option = machine->phase == MACHINE_PHASE_REFILL ?
                                                  MACHINE_ADMIN_REFILL : MACHINE_ADMIN_DIAGNOSIS;
            machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, NULL);
            machine_state_move(option, MACHINE_ADMIN_OPTION_COUNT);
        } else {
            ESP_LOGI(TAG, "Ignoring input kind=%d in %s", event->kind, machine_phase_name(machine->phase));
        }
        return;
    }
    if (event->kind == INPUT_CANCEL) {
        user_auth_clear();
        machine_state_set_phase(MACHINE_PHASE_LOGIN, NULL);
    } else if (event->kind == INPUT_ENCODER) {
        machine_state_move(event->value, MACHINE_ADMIN_OPTION_COUNT);
        ESP_LOGI(TAG, "Admin encoder steps=%" PRId32 " selected=%d -> %d",
                 event->value, machine->selected_index, machine_state_get().selected_index);
    } else if (event->kind == INPUT_OK) {
        switch (machine->selected_index) {
        case MACHINE_ADMIN_CAPSULES:
            admin_capsules();
            break;
        case MACHINE_ADMIN_REFILL:
            ESP_LOGI(TAG, "Mock refill: top open; no actuator command sent");
            machine_state_set_phase(MACHINE_PHASE_REFILL, NULL);
            break;
        case MACHINE_ADMIN_DIAGNOSIS:
            machine_state_set_phase(MACHINE_PHASE_DIAGNOSIS, NULL);
            break;
        default:
            ESP_LOGE(TAG, "Invalid administrator option: %d", machine->selected_index);
            machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, "Invalid menu selection");
            break;
        }
    } else {
        ESP_LOGI(TAG, "Ignoring input kind=%d in admin menu", event->kind);
    }
}

void user_input_task(void *arg)
{
    input_event_t event;

    ESP_LOGI(TAG, "started, waiting for input");
    for (;;) {
        xQueueReceive(user_input_queue, &event, portMAX_DELAY);
        const machine_state_snapshot_t machine = machine_state_get();
        const user_auth_snapshot_t auth = user_auth_get();
        if (admin_phase(machine.phase)) {
            admin_input(&machine, &event);
            continue;
        }
        if (event.kind == INPUT_CANCEL && machine.phase == MACHINE_PHASE_SELECTION && auth.is_admin) {
            machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, NULL);
            continue;
        }
        if (!machine_accepts_input()) {
            ESP_LOGW(TAG, "Ignoring input while machine is %s", machine_state_name(machine_state_get().state));
            continue;
        }

        if (event.kind == INPUT_CARD) {
            login(event.card_identifier);
            continue;
        }

        if (machine.phase == MACHINE_PHASE_SELECTION) {
            if (event.kind == INPUT_CANCEL) {
                user_auth_clear();
                machine_state_set_phase(MACHINE_PHASE_LOGIN, NULL);
            } else if (event.kind == INPUT_ENCODER) {
                machine_state_move(event.value, module_count());
                machine_state_clear_message(); /* it was about the previous capsule */
            } else if (event.kind == INPUT_OK) {
                
                char message[MACHINE_STATE_MESSAGE_SIZE];
                size_t count;
                if (user_auth_get().remaining_capsules <= 0) {
                    fail_with_message("No capsules remaining");
                } else if (!modules_available_for_selection(message, sizeof(message), &count)) {
                    fail_with_message(message);
                } else if ((size_t)machine.selected_index >= count) {
                    fail_with_message("Selection is no longer available");
                } else {
                    request_dispense(machine.selected_index);
                }
            }
        } else {
            ESP_LOGI(TAG, "Ignoring input kind=%d value=%" PRId32 " in %s", (int)event.kind, event.value,
                     machine_phase_name(machine.phase));
        }
    }
}
