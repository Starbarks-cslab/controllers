/* Test 1: the potentiometer sets the servo position. */

#include <stdlib.h>

#include "driver/ledc.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_log.h"

#include "maintenance_pins.h"
#include "test_servo.h"

/* Standard hobby servo signal: one pulse every 20 ms, its width is the angle. */
#define SERVO_PERIOD_US    20000
#define SERVO_MIN_PULSE_US 500  /* 0 degrees */
#define SERVO_MAX_PULSE_US 2500 /* 180 degrees */
#define SERVO_DUTY_BITS    14

/* Wiper voltage at full turn, set by the resistor in series with the pot. */
#define POT_MAX_MV         2450
#define POT_SAMPLES        8

/* Only log moves larger than this, to keep the console readable. */
#define LOG_STEP_US        50

static const char *TAG = "test_servo";

static adc_oneshot_unit_handle_t adc;
static adc_cali_handle_t adc_cali;

static int read_pot_mv(void)
{
    int sum = 0;

    for (int i = 0; i < POT_SAMPLES; i++) {
        int mv = 0;
        ESP_ERROR_CHECK(adc_oneshot_get_calibrated_result(adc, adc_cali, POT_ADC_CHANNEL, &mv));
        sum += mv;
    }
    return sum / POT_SAMPLES;
}

static void set_pulse_us(int pulse_us)
{
    uint32_t duty = (uint32_t)pulse_us * (1U << SERVO_DUTY_BITS) / SERVO_PERIOD_US;

    ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty));
    ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));
}

void test_servo_init(void)
{
    const adc_oneshot_unit_init_cfg_t unit = {
        .unit_id = ADC_UNIT_1,
    };
    const adc_oneshot_chan_cfg_t channel = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    const adc_cali_curve_fitting_config_t cali = {
        .unit_id = ADC_UNIT_1,
        .chan = POT_ADC_CHANNEL,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_DEFAULT,
    };
    const ledc_timer_config_t timer = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .timer_num = LEDC_TIMER_0,
        .duty_resolution = SERVO_DUTY_BITS,
        .freq_hz = 1000000 / SERVO_PERIOD_US,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    const ledc_channel_config_t pwm = {
        .gpio_num = SERVO_GPIO,
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel = LEDC_CHANNEL_0,
        .timer_sel = LEDC_TIMER_0,
        .duty = 0, /* no pulses until the first run, so the servo stays put */
    };

    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, POT_ADC_CHANNEL, &channel));
    ESP_ERROR_CHECK(adc_cali_create_scheme_curve_fitting(&cali, &adc_cali));
    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ESP_ERROR_CHECK(ledc_channel_config(&pwm));
}

void test_servo_run(void)
{
    static int logged_pulse_us;
    int mv = read_pot_mv();
    int pulse_us;

    if (mv > POT_MAX_MV) {
        mv = POT_MAX_MV;
    }
    pulse_us = SERVO_MIN_PULSE_US
               + mv * (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US) / POT_MAX_MV;
    set_pulse_us(pulse_us);

    if (abs(pulse_us - logged_pulse_us) >= LOG_STEP_US) {
        logged_pulse_us = pulse_us;
        ESP_LOGI(TAG, "pot %d mV -> pulse %d us (%d deg)", mv, pulse_us,
                 (pulse_us - SERVO_MIN_PULSE_US) * 180
                     / (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US));
    }
}
