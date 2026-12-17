#include <stdio.h>

#include "driver/gpio.h"
#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define IR_SENSOR_GPIO GPIO_NUM_3

extern int ir_sensor_obstacle_detected(void);

void app_main(void)
{
    const gpio_config_t ir_sensor_config = {
        .pin_bit_mask = 1ULL << IR_SENSOR_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE,
    };
    ESP_ERROR_CHECK(gpio_config(&ir_sensor_config));

    for (;;) {
        if (ir_sensor_obstacle_detected()) {
            printf("Obstacle detected!\n");
        } else {
            printf("Path clear.\n");
        }
        vTaskDelay(pdMS_TO_TICKS(200));
    }
}
