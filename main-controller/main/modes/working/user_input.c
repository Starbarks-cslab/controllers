/**
 * @brief User Input task for handling NFC card reader, rotary encoder, OK and CANCEL buttons.
 * @file user_input.c
 */    

#include <inttypes.h>

#include "esp_log.h"

#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "state/selection_state.h"
#include "service/service.h"
#include "tasks.h"

static const char *TAG = "S3-01 user_input";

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
        if (state != MACHINE_IDLE && state != MACHINE_WORKING) {
            ESP_LOGW(TAG, "Ignoring input while machine is %s", machine_state_name(state));
            continue;
        }
        
        // Login
        if (event.kind == INPUT_CARD) {

            user_auth_clear();
            selection_state_clear();

            status = 0;
            int64_t remaining_capsules;
            err = authenticate_card(event.card_identifier, &remaining_capsules, &status);
            if (err != ESP_OK) {
                ESP_LOGW(TAG, "Card authentication failed: %s (HTTP %d)", esp_err_to_name(err), status);
                continue;
            }

            state = machine_state_get().state;
            if (state != MACHINE_IDLE && state != MACHINE_WORKING) {
                ESP_LOGW(TAG, "Discarding authentication while machine is %s", machine_state_name(state));
                continue;
            }

            status = 0;
            err = machine_identity_refresh(&status);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Identity refresh failed: %s (HTTP %d)", esp_err_to_name(err), status);
                continue;
            }

            state = machine_state_get().state;
            if (state != MACHINE_IDLE && state != MACHINE_WORKING) {
                ESP_LOGW(TAG, "Discarding authentication while machine is %s", machine_state_name(state));
                continue;
            }

            err = user_auth_set_session(event.card_identifier, remaining_capsules);
            if (err != ESP_OK) {
                ESP_LOGE(TAG, "Could not establish user session: %s", esp_err_to_name(err));
            } else {
                ESP_LOGI(TAG, "User session established");
            }

        } else {
            ESP_LOGI(TAG, "input kind=%d value=%" PRId32, (int)event.kind, event.value);
        }
    }
}
