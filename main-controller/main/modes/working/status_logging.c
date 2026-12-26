/**
 * @brief Status and Logging task for updating the serial console, LEDs and LCD.
 * @file status_logging.c
 */    

#include <inttypes.h>
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "sdkconfig.h"

#if CONFIG_MACHINE_ILI9488_DISPLAY
#include "display.h"
#endif
#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "task_config.h"
#include "tasks.h"

static const char *TAG = "S3-05 status_logging";

void status_logging_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", STATUS_LOGGING_PERIOD_MS);
#if CONFIG_MACHINE_ILI9488_DISPLAY
    esp_err_t display_err = display_init();
    if (display_err != ESP_OK) {
        ESP_LOGE(TAG, "Display initialization failed: %s", esp_err_to_name(display_err));
    }
#endif
    for (;;) {
        /* TODO: refresh the LEDs. */
        const machine_state_snapshot_t machine = machine_state_get();
        const user_auth_snapshot_t auth = user_auth_get();
        const char *detail = machine.reason[0] ? machine.reason : machine.message;
        char selection[160] = "";
        const machine_snapshot_t *identity = NULL;
        if (machine.phase == MACHINE_PHASE_SELECTION) {
            identity = machine_identity_acquire();
            if (identity && machine.selected_index >= 0 &&
                (size_t)machine.selected_index < identity->module_count) {
                const machine_module_t *module = &identity->modules[machine.selected_index];
                const char *reason = machine_module_unavailable_reason(module);
                snprintf(selection, sizeof(selection), "Capsule: %.64s | %s%s",
                         module->flavor_id, reason ? "Unavailable: " : "",
                         reason ? reason : "Available");
            } else {
                snprintf(selection, sizeof(selection), "Selection is no longer available");
            }
        }
#if CONFIG_MACHINE_ILI9488_DISPLAY
        if (display_err == ESP_OK) {
            display_update(&machine, &auth, identity);
        }
#endif
        if (machine.phase == MACHINE_PHASE_SELECTION) machine_identity_release();
        ESP_LOGI(TAG, "machine=%s phase=%s user=%s budget=%" PRId64 " selected=%d msg=\"%s\" selection=\"%s\"",
                 machine_state_name(machine.state), machine_phase_name(machine.phase),
                 auth.card_identifier[0] ? "yes" : "no", auth.remaining_capsules,
                 machine.selected_index, detail, selection);
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(STATUS_LOGGING_PERIOD_MS));
    }
}
