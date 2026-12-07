/* Maintenance mode: runs the test selected with the test button. */

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/gpio.h"
#include "esp_log.h"

#include "maintenance.h"
#include "maintenance_pins.h"
#include "task_config.h"

static const char *TAG = "maintenance";

static bool button_is_down(void)
{
    return gpio_get_level(MAINTENANCE_BUTTON_GPIO) == 0;
}

bool maintenance_requested(void)
{
    const gpio_config_t button = {
        .pin_bit_mask = 1ULL << MAINTENANCE_BUTTON_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };

    ESP_ERROR_CHECK(gpio_config(&button));
    vTaskDelay(pdMS_TO_TICKS(50)); /* let the pull-up settle */
    return button_is_down();
}

void maintenance_task(void *arg)
{
    TickType_t last_wake = xTaskGetTickCount();
    bool was_down = true; /* still held from entering maintenance */
    int test = 1;

    ESP_LOGI(TAG, "started, test %d", test);
    for (;;) {
        /* One sample per period is enough to debounce the button. */
        bool is_down = button_is_down();
        if (is_down && !was_down) {
            test = test % MAINTENANCE_TEST_COUNT + 1;
            ESP_LOGI(TAG, "test %d", test);
        }
        was_down = is_down;

        switch (test) {
        /* TODO: add the main controller tests. */
        default:
            break;
        }

        xTaskDelayUntil(&last_wake, pdMS_TO_TICKS(MAINTENANCE_PERIOD_MS));
    }
}
