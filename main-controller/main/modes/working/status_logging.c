/**
 * @brief Status and Logging task for updating the serial console, LEDs and LCD.
 * @file status_logging.c
 */    

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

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

#if CONFIG_MACHINE_ILI9488_DISPLAY
static machine_state_snapshot_t last_machine;
static user_auth_snapshot_t last_auth;
static bool have_last_view;

static bool view_changed(const machine_state_snapshot_t *machine, const user_auth_snapshot_t *auth)
{
    return !have_last_view || machine->state != last_machine.state ||
           machine->phase != last_machine.phase || machine->selected_index != last_machine.selected_index ||
           strcmp(machine->reason, last_machine.reason) != 0 ||
           strcmp(machine->message, last_machine.message) != 0 ||
           auth->remaining_capsules != last_auth.remaining_capsules || auth->is_admin != last_auth.is_admin ||
           strcmp(auth->card_identifier, last_auth.card_identifier) != 0 ||
           strcmp(auth->name, last_auth.name) != 0;
}

/* What the selection screen shows of the modules: presence, availability and
 * capsule count. It changes when a module reports another weight over BLE. */
static uint32_t last_stock;

static uint32_t stock_view(void)
{
    uint32_t view = 2166136261u;
    const machine_snapshot_t *identity = machine_identity_acquire();
    for (size_t i = 0; identity && i < identity->module_count; ++i) {
        const machine_module_t *module = &identity->modules[i];
        const machine_stock_t stock = machine_module_stock(module);
        uint32_t capsules = 0;
        if (stock != MACHINE_STOCK_UNCERTAIN) {
            const double count = floor(fmax(0, module->weight_grams - module->sensor_tolerance) /
                                       module->unit_weight);
            capsules = count < 1000000 ? (uint32_t)count : 1000000;
        }
        view = (view ^ (capsules << 3 | (uint32_t)stock << 1 | module->ble_confirmed)) * 16777619u;
    }
    machine_identity_release();
    return view;
}
#endif

void status_logging_task(void *arg)
{
    ESP_LOGI(TAG, "started, log period %d ms", STATUS_LOGGING_PERIOD_MS);
#if CONFIG_MACHINE_ILI9488_DISPLAY
    ESP_LOGI(TAG, "display poll period %d ms", DISPLAY_UPDATE_PERIOD_MS);
    const TickType_t period = pdMS_TO_TICKS(DISPLAY_UPDATE_PERIOD_MS);
    esp_err_t display_err = display_init();
    if (display_err != ESP_OK) {
        ESP_LOGE(TAG, "Display initialization failed: %s", esp_err_to_name(display_err));
    }
#else
    const TickType_t period = pdMS_TO_TICKS(STATUS_LOGGING_PERIOD_MS);
#endif
    TickType_t last_wake = xTaskGetTickCount();
    TickType_t last_log = last_wake - pdMS_TO_TICKS(STATUS_LOGGING_PERIOD_MS);
    for (;;) {
        /* TODO: refresh the LEDs. */
        const TickType_t now = xTaskGetTickCount();
        const bool log_due = (TickType_t)(now - last_log) >= pdMS_TO_TICKS(STATUS_LOGGING_PERIOD_MS);
        const machine_state_snapshot_t machine = machine_state_get();
        const user_auth_snapshot_t auth = user_auth_get();
        bool refresh = log_due;
#if CONFIG_MACHINE_ILI9488_DISPLAY
        refresh = refresh || (display_err == ESP_OK && view_changed(&machine, &auth));
        uint32_t stock = last_stock;
        if (display_err == ESP_OK && machine.phase == MACHINE_PHASE_SELECTION &&
            auth.card_identifier[0] != '\0') {
            stock = stock_view();
            refresh = refresh || stock != last_stock;
        }
#endif
        if (!refresh) {
            xTaskDelayUntil(&last_wake, period);
            continue;
        }
        const char *detail = machine.reason[0] ? machine.reason : machine.message;
        char selection[160] = "";
        /* Authentication starts only after identity initialization succeeds. */
        const bool has_session = auth.card_identifier[0] != '\0';
        const machine_snapshot_t *identity = has_session ? machine_identity_acquire() : NULL;
        if (machine.phase == MACHINE_PHASE_SELECTION) {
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
            last_machine = machine;
            last_auth = auth;
            last_stock = stock;
            have_last_view = true;
        }
#endif
        if (has_session) machine_identity_release();
        /* The console shows the machine status when it changes, not every period. */
        static char logged[480];
        static char line[480]; /* static: keeps the task stack small */
        snprintf(line, sizeof(line), "%s / %s | user %s, budget %" PRId64 "%s%s%s%s",
                 machine_state_name(machine.state), machine_phase_name(machine.phase),
                 auth.card_identifier[0] ? "logged in" : "none", auth.remaining_capsules,
                 selection[0] ? " | " : "", selection, detail[0] ? " | " : "", detail);
        if (strcmp(line, logged) != 0) {
            ESP_LOGI(TAG, "%s", line);
            strcpy(logged, line);
        }
        if (log_due) last_log = now;
        xTaskDelayUntil(&last_wake, period);
    }
}
