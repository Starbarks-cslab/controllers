/**
 * @brief User Input task for handling NFC card reader, rotary encoder, OK and CANCEL buttons.
 * @file user_input.c
 */    

#include <inttypes.h>

#include "esp_log.h"
#include "esp_random.h"
#include "ble/ble.h"

#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "state/selection_state.h"
#include "service/service.h"
#include "tasks.h"

static const char *TAG = "S3-01 user_input";

static void reject(const char *message)
{
    selection_state_message(message, SELECTION_ERROR);
    ESP_LOGW(TAG, "%s", message);
}

static void dispense(void)
{
    static uint32_t request_id;
    user_auth_snapshot_t auth = user_auth_get();
    selection_state_snapshot_t selection = selection_state_get();
    if (!auth.card_identifier[0]) {
        reject("Please scan your card");
        return;
    }
    if (auth.remaining_capsules <= 0) {
        reject("No capsules remaining");
        return;
    }
    if (!selection.has_selection || !selection.available) {
        reject("Module unavailable");
        return;
    }

    if (!request_id) request_id = esp_random();
    if (++request_id == 0) ++request_id;
    if (machine_state_get().state != MACHINE_IDLE ||
        ble_dispense(selection.module_id, request_id) != ESP_OK) {
        reject("Cannot start dispense");
        return;
    }
    machine_state_send_event(MACHINE_EVENT_WORK_STARTED);
    selection_state_message("Dispensing", SELECTION_PENDING);
    ESP_LOGI(TAG, "Dispensing module=%s request=%" PRIu32, selection.module_id, request_id);

    /* Keep this task the sole session owner. Drain inputs while pending so
     * a second OK or card cannot replay or replace the active transaction. */
    char reason[96] = "Unknown dispense result";
    esp_err_t result;
    while ((result = ble_dispense_result(request_id, reason, sizeof(reason))) == ESP_ERR_NOT_FINISHED) {
        input_event_t ignored;
        if (xQueueReceive(user_input_queue, &ignored, pdMS_TO_TICKS(50)) == pdTRUE) {
            ESP_LOGW(TAG, "Ignoring input while dispensing");
        }
    }
    if (result == ESP_OK) user_auth_record_dispense();
    selection_state_message(reason, result == ESP_OK ? SELECTION_SUCCESS : SELECTION_ERROR);
    ESP_LOGI(TAG, "Dispense request=%" PRIu32 " result=%s", request_id, reason);
    machine_state_send_event(MACHINE_EVENT_WORK_FINISHED);
}

void user_input_task(void *arg)
{
    input_event_t event;

    int status = 0;
    esp_err_t err = machine_identity_refresh(&status);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Startup identity refresh failed: %s (HTTP %d)", esp_err_to_name(err), status);
    }

    ESP_LOGI(TAG, "started, waiting for input");
    for (;;) {
        
        xQueueReceive(user_input_queue, &event, portMAX_DELAY);
        machine_state_t state = machine_state_get().state;
        if (state != MACHINE_IDLE) {
            ESP_LOGW(TAG, "Ignoring input while machine is %s", machine_state_name(state));
            continue;
        }
        
        // Login
        if (event.kind == INPUT_CARD) {

            user_auth_clear();
            selection_state_clear();
            selection_state_message("Checking card", SELECTION_INFO);

            status = 0;
            int64_t remaining_capsules;
            err = authenticate_card(event.card_identifier, &remaining_capsules, &status);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "Card authentication failed: %s (HTTP %d)", esp_err_to_name(err), status);
                reject("Card authentication failed");
                continue;
            }

            state = machine_state_get().state;
            if (state != MACHINE_IDLE) {
                selection_state_clear();
                ESP_LOGW(TAG, "Discarding authentication while machine is %s", machine_state_name(state));
                continue;
            }

            status = 0;
            err = machine_identity_refresh(&status);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Identity refresh failed: %s (HTTP %d)", esp_err_to_name(err), status);
                reject("Module configuration unavailable");
                continue;
            }

            state = machine_state_get().state;
            if (state != MACHINE_IDLE) {
                selection_state_clear();
                ESP_LOGW(TAG, "Discarding authentication while machine is %s", machine_state_name(state));
                continue;
            }

            err = user_auth_set_session(event.card_identifier, remaining_capsules);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Could not establish user session: %s", esp_err_to_name(err));
                reject("Could not start session");
            } else {
                selection_state_set(0);
                ESP_LOGI(TAG, "User session established");
            }
        } else if (event.kind == INPUT_CANCEL) {
            user_auth_clear();
            selection_state_cancel();
            ESP_LOGI(TAG, "Session ended");
        } else if (event.kind == INPUT_ENCODER) {
            if (!user_auth_get().card_identifier[0]) {
                reject("Please scan your card");
                continue;
            }
            selection_state_move(event.value);
            selection_state_snapshot_t selected = selection_state_get();
            ESP_LOGI(TAG, "Selected module=%s available=%d", selected.module_id, selected.available);
        } else if (event.kind == INPUT_OK) {
            dispense();
        }
    }
}
