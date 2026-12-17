/**
 * @brief Status and Logging task for updating the serial console, LEDs and LCD.
 * @file status_logging.c
 */    

#include <inttypes.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "state/machine_state.h"
#include "state/user_auth.h"
#include "task_config.h"
#include "tasks.h"

static const char *TAG = "S3-05 status_logging";

void status_logging_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();

    ESP_LOGI(TAG, "started, period %d ms", STATUS_LOGGING_PERIOD_MS);
    for (;;) {
        /* TODO: refresh the LEDs and the LCD. */
        const machine_state_snapshot_t machine = machine_state_get();
        const user_auth_snapshot_t auth = user_auth_get();
        const char *detail = machine.reason[0] ? machine.reason : machine.message;
        ESP_LOGI(TAG, "machine=%s phase=%s user=%s budget=%" PRId64 " selected=%d msg=\"%s\"",
                 machine_state_name(machine.state), machine_phase_name(machine.phase),
                 auth.card_identifier[0] ? "yes" : "no", auth.remaining_capsules,
                 machine.selected_index, detail);
        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(STATUS_LOGGING_PERIOD_MS));
    }
}
