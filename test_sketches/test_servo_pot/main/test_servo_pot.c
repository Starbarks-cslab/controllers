/*
 * Servo control with a potentiometer, plus an IR sensor (module controller,
 * ESP32-C3).
 *
 * The pot wiper is read on ADC1 and its voltage sets the width of the servo
 * pulse. The IR sensor's digital output is watched with an interrupt, so a
 * capsule that passes faster than the loop period is still seen. Readings,
 * the commanded position and IR events are printed on the serial monitor.
 */

#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>

#include "driver/gpio.h"
#include "driver/ledc.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

/* Pins */
#define POT_ADC_UNIT       ADC_UNIT_1
#define POT_ADC_CHANNEL    ADC_CHANNEL_0 /* GPIO0 */
#define SERVO_GPIO         10
#define IR_GPIO            GPIO_NUM_1

/* Level of the IR output while an object is in front of it. Most IR obstacle
 * modules pull the output low on detection; set to 1 for an active-high one. */
#define IR_ACTIVE_LEVEL    0

/* Standard hobby servo signal: one pulse every 20 ms, its width is the angle. */
#define SERVO_PERIOD_US    20000
#define SERVO_MIN_PULSE_US 500  /* 0 degrees */
#define SERVO_MAX_PULSE_US 2500 /* 180 degrees */
#define SERVO_MAX_DEG      180
#define SERVO_DUTY_BITS    14

/* Wiper voltage range mapped to 0..180 degrees (see "seen" in the output). */
#define POT_MIN_MV         0
#define POT_MAX_MV         2450
#define POT_SAMPLES        8

#define LOOP_PERIOD_MS     20   /* one update per servo period */
#define LOG_STEP_DEG       2    /* log when the angle moves this much... */
#define LOG_INTERVAL_US    1000000 /* ...or at least once a second */

/* One IR edge, timestamped in the interrupt. */
typedef struct {
    int level;
    int64_t at_us;
} ir_edge_t;

static adc_oneshot_unit_handle_t adc;
static QueueHandle_t ir_edges;
static adc_cali_handle_t adc_cali; /* NULL when the chip has no calibration */

static void read_pot(int *raw, int *mv)
{
    int raw_sum = 0;

    for (int i = 0; i < POT_SAMPLES; i++) {
        int r = 0;
        ESP_ERROR_CHECK(adc_oneshot_read(adc, POT_ADC_CHANNEL, &r));
        raw_sum += r;
    }
    *raw = raw_sum / POT_SAMPLES;

    if (adc_cali != NULL) {
        ESP_ERROR_CHECK(adc_cali_raw_to_voltage(adc_cali, *raw, mv));
    } else {
        /* Rough estimate: 12 dB attenuation reads about 0..2500 mV on the C3. */
        *mv = *raw * 2500 / 4095;
    }
}

static uint32_t pulse_to_duty(int pulse_us)
{
    return (uint32_t)pulse_us * (1U << SERVO_DUTY_BITS) / SERVO_PERIOD_US;
}

static void init_adc(void)
{
    const adc_oneshot_unit_init_cfg_t unit = {
        .unit_id = POT_ADC_UNIT,
    };
    const adc_oneshot_chan_cfg_t channel = {
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };
    const adc_cali_curve_fitting_config_t cali = {
        .unit_id = POT_ADC_UNIT,
        .chan = POT_ADC_CHANNEL,
        .atten = ADC_ATTEN_DB_12,
        .bitwidth = ADC_BITWIDTH_12,
    };

    ESP_ERROR_CHECK(adc_oneshot_new_unit(&unit, &adc));
    ESP_ERROR_CHECK(adc_oneshot_config_channel(adc, POT_ADC_CHANNEL, &channel));

    esp_err_t err = adc_cali_create_scheme_curve_fitting(&cali, &adc_cali);
    if (err == ESP_OK) {
        printf("ADC calibration: curve fitting (eFuse)\n");
    } else {
        adc_cali = NULL;
        printf("ADC calibration: not available (%s), using a rough estimate\n",
               esp_err_to_name(err));
    }
}

static void IRAM_ATTR ir_isr(void *arg)
{
    ir_edge_t edge = {
        .level = gpio_get_level(IR_GPIO),
        .at_us = esp_timer_get_time(),
    };
    BaseType_t woken = pdFALSE;

    xQueueSendFromISR(ir_edges, &edge, &woken);
    portYIELD_FROM_ISR(woken);
}

static void init_ir(void)
{
    const gpio_config_t io = {
        .pin_bit_mask = 1ULL << IR_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, /* harmless with a push-pull output */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };

    ir_edges = xQueueCreate(32, sizeof(ir_edge_t));
    ESP_ERROR_CHECK(gpio_config(&io));
    ESP_ERROR_CHECK(gpio_install_isr_service(0));
    ESP_ERROR_CHECK(gpio_isr_handler_add(IR_GPIO, ir_isr, NULL));
}

static bool ir_detected(int level)
{
    return level == IR_ACTIVE_LEVEL;
}

static void init_servo(void)
{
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
        .duty = 0, /* no pulses until the first reading */
    };

    ESP_ERROR_CHECK(ledc_timer_config(&timer));
    ESP_ERROR_CHECK(ledc_channel_config(&pwm));
}

void app_main(void)
{
    printf("\n=== Servo + potentiometer test ===\n");
    printf("Pot wiper : GPIO0 (ADC1 channel 0), %d..%d mV -> 0..%d deg\n",
           POT_MIN_MV, POT_MAX_MV, SERVO_MAX_DEG);
    printf("Servo     : GPIO%d, %d Hz, pulse %d..%d us, %d-bit duty (%lu..%lu)\n",
           SERVO_GPIO, 1000000 / SERVO_PERIOD_US, SERVO_MIN_PULSE_US,
           SERVO_MAX_PULSE_US, SERVO_DUTY_BITS,
           (unsigned long)pulse_to_duty(SERVO_MIN_PULSE_US),
           (unsigned long)pulse_to_duty(SERVO_MAX_PULSE_US));
    printf("IR sensor : GPIO%d, active %s\n", IR_GPIO,
           IR_ACTIVE_LEVEL ? "high" : "low");

    init_adc();
    init_servo();
    init_ir();

    int ir_level = gpio_get_level(IR_GPIO);
    int ir_count = 0;
    int64_t ir_since_us = esp_timer_get_time();
    printf("IR at start: %s (level %d)\n",
           ir_detected(ir_level) ? "OBJECT" : "clear", ir_level);
    printf("Turn the potentiometer, or pass something in front of the IR sensor.\n\n");

    int seen_min_mv = 1 << 30;
    int seen_max_mv = 0;
    int logged_deg = -100;
    int64_t logged_at_us = 0;
    TickType_t wake = xTaskGetTickCount();

    for (;;) {
        ir_edge_t edge;
        while (xQueueReceive(ir_edges, &edge, 0) == pdTRUE) {
            if (edge.level == ir_level) {
                continue; /* bounce or an edge too short to read back */
            }
            int64_t held_us = edge.at_us - ir_since_us;
            ir_level = edge.level;
            ir_since_us = edge.at_us;
            if (ir_detected(ir_level)) {
                ir_count++;
                printf("IR: object detected (#%d), was clear for %lld ms\n",
                       ir_count, held_us / 1000);
            } else {
                printf("IR: clear, object was there for %lld.%03lld ms\n",
                       held_us / 1000, held_us % 1000);
            }
        }

        int raw, mv;
        read_pot(&raw, &mv);

        if (mv < seen_min_mv) seen_min_mv = mv;
        if (mv > seen_max_mv) seen_max_mv = mv;

        int span_mv = mv - POT_MIN_MV;
        if (span_mv < 0) span_mv = 0;
        if (span_mv > POT_MAX_MV - POT_MIN_MV) span_mv = POT_MAX_MV - POT_MIN_MV;

        int pulse_us = SERVO_MIN_PULSE_US
                       + span_mv * (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US)
                             / (POT_MAX_MV - POT_MIN_MV);
        uint32_t duty = pulse_to_duty(pulse_us);
        int deg = (pulse_us - SERVO_MIN_PULSE_US) * SERVO_MAX_DEG
                  / (SERVO_MAX_PULSE_US - SERVO_MIN_PULSE_US);
        int percent = span_mv * 100 / (POT_MAX_MV - POT_MIN_MV);

        ESP_ERROR_CHECK(ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0));

        int64_t now_us = esp_timer_get_time();
        if (abs(deg - logged_deg) >= LOG_STEP_DEG
            || now_us - logged_at_us >= LOG_INTERVAL_US) {
            logged_deg = deg;
            logged_at_us = now_us;
            printf("raw %4d | %4d mV | %3d%% | pulse %4d us | duty %5lu | %3d deg"
                   " | seen %d..%d mV | IR %s, %d detections\n",
                   raw, mv, percent, pulse_us, (unsigned long)duty, deg,
                   seen_min_mv, seen_max_mv,
                   ir_detected(ir_level) ? "OBJECT" : "clear", ir_count);
        }

        vTaskDelayUntil(&wake, pdMS_TO_TICKS(LOOP_PERIOD_MS));
    }
}
