/* Dispenser servo PWM. dispense() itself is in assembly: see dispense.S. */

#include "servo.h"

#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_log.h"

/* Standard hobby servo signal: one pulse every 20 ms, its width is the angle. */
#define SERVO_PERIOD_US    20000
#define SERVO_MIN_PULSE_US 500  /* 0 degrees */
#define SERVO_MAX_PULSE_US 2500 /* 180 degrees */
#define SERVO_DUTY_BITS    14

#define SERVO_SPEED_MODE   LEDC_LOW_SPEED_MODE
#define SERVO_TIMER        LEDC_TIMER_0
#define SERVO_CHANNEL      LEDC_CHANNEL_0

/* Travel time per degree (SG90-class: about 0.1 s per 60 degrees, with
 * margin), plus a fixed settle time once the horn stops. */
#define SERVO_MS_PER_DEG   3
#define SERVO_SETTLE_MS    100

static const char *TAG = "servo";

/* Last commanded angle; -1 until the first move, when the position is unknown. */
static int current_deg = -1;

static bool angle_valid(int angle_deg)
{
    return angle_deg >= 0 && angle_deg <= SERVO_MAX_DEG;
}

esp_err_t servo_init(void)
{
    const ledc_timer_config_t timer = {
        .speed_mode = SERVO_SPEED_MODE,
        .timer_num = SERVO_TIMER,
        .duty_resolution = SERVO_DUTY_BITS,
        .freq_hz = 1000000 / SERVO_PERIOD_US,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t pwm = {
        .gpio_num = SERVO_SIGNAL_GPIO,
        .speed_mode = SERVO_SPEED_MODE,
        .channel = SERVO_CHANNEL,
        .timer_sel = SERVO_TIMER,
        .duty = 0, /* no pulses until the first move, so the servo stays put */
    };

    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "ledc_timer_config");
    ESP_RETURN_ON_ERROR(ledc_channel_config(&pwm), TAG, "ledc_channel_config");

    ESP_LOGI(TAG, "GPIO%d", SERVO_SIGNAL_GPIO);
    return ESP_OK;
}

esp_err_t servo_move_to(int angle_deg)
{
    ESP_RETURN_ON_FALSE(angle_valid(angle_deg), ESP_ERR_INVALID_ARG, TAG,
                        "angle %d out of range", angle_deg);

    const int pulse_us = SERVO_MIN_PULSE_US
                         + angle_deg * (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US)
                               / SERVO_MAX_DEG;
    const uint32_t duty = (uint32_t)pulse_us * (1U << SERVO_DUTY_BITS) / SERVO_PERIOD_US;

    ESP_RETURN_ON_ERROR(ledc_set_duty(SERVO_SPEED_MODE, SERVO_CHANNEL, duty),
                        TAG, "ledc_set_duty");
    ESP_RETURN_ON_ERROR(ledc_update_duty(SERVO_SPEED_MODE, SERVO_CHANNEL),
                        TAG, "ledc_update_duty");

    /* From an unknown position, allow for the full travel. */
    const int travel_deg = current_deg < 0 ? SERVO_MAX_DEG : abs(angle_deg - current_deg);
    current_deg = angle_deg;
    vTaskDelay(pdMS_TO_TICKS(travel_deg * SERVO_MS_PER_DEG + SERVO_SETTLE_MS));
    return ESP_OK;
}
