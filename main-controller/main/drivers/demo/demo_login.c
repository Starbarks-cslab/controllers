/**
 * @brief Demo login: presents a fixed card whenever the machine waits for one.
 * @file demo_login.c
 *
 * Stands in for the NFC reader on a bench without peripherals. The card goes
 * through the same queue and login path as a real one.
 */

#include "demo_login.h"

#include <string.h>

#include "esp_log.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "state/machine_state.h"
#include "state/user_auth.h"
#include "task_config.h"

/* Time on the login screen before the card is presented again, so the result
 * of the previous attempt stays readable. */
#define DEMO_LOGIN_DELAY_MS 5000
#define DEMO_LOGIN_POLL_MS  500

static const char *TAG = "demo_login";

static bool waiting_for_card(void)
{
    const machine_state_snapshot_t machine = machine_state_get();
    return (machine.state == MACHINE_IDLE || machine.state == MACHINE_WORKING) &&
           machine.phase == MACHINE_PHASE_LOGIN;
}

static void demo_login_task(void *arg)
{
    QueueHandle_t queue = arg;
    input_event_t event = {.kind = INPUT_CARD};
    memcpy(event.card_identifier, CONFIG_MACHINE_DEMO_CARD, sizeof(CONFIG_MACHINE_DEMO_CARD));

    ESP_LOGW(TAG, "Demo login enabled: card %s is presented automatically", CONFIG_MACHINE_DEMO_CARD);
    uint32_t waited_ms = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(DEMO_LOGIN_POLL_MS));
        if (!waiting_for_card()) {
            waited_ms = 0;
            continue;
        }
        waited_ms += DEMO_LOGIN_POLL_MS;
        if (waited_ms < DEMO_LOGIN_DELAY_MS) continue;
        waited_ms = 0;
        if (xQueueSend(queue, &event, 0) == pdTRUE) {
            ESP_LOGI(TAG, "Presented card %s", CONFIG_MACHINE_DEMO_CARD);
        } else {
            ESP_LOGW(TAG, "Input queue full; card not presented");
        }
    }
}

esp_err_t demo_login_start(QueueHandle_t queue)
{
    _Static_assert(sizeof(CONFIG_MACHINE_DEMO_CARD) <= USER_AUTH_CARD_IDENTIFIER_SIZE,
                   "MACHINE_DEMO_CARD is too long");
    if (queue == NULL || !user_auth_valid_card_identifier(CONFIG_MACHINE_DEMO_CARD)) {
        return ESP_ERR_INVALID_ARG;
    }
    return xTaskCreatePinnedToCore(demo_login_task, "demo_login", DEMO_LOGIN_STACK, queue,
                                   DEMO_LOGIN_PRIORITY, NULL, DEMO_LOGIN_CORE) == pdPASS
               ? ESP_OK : ESP_ERR_NO_MEM;
}
