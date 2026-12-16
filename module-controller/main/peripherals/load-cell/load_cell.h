#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "driver/gpio.h"
#include "esp_err.h"

/*
 * Load cell (10 kg) through an HX711 amplifier on channel A, gain 128. The
 * HX711 is accessed in assembly (hx711.S) through the GPIO and IO MUX
 * registers; the C functions below add timeouts, tare and scaling.
 * Not thread-safe: use from one task (C3-01 Sensors).
 */

#include "../pins.h"

/*
 * Raw counts per gram. Placeholder for a 1 mV/V cell at 3.3 V: calibrate with
 * load_cell_calibrate() and put the measured value here.
 */
#define LOAD_CELL_COUNTS_PER_GRAM 215.0f

/* The HX711 runs at 10 samples/s: one sample every 100 ms. */
#define LOAD_CELL_SAMPLE_TIMEOUT pdMS_TO_TICKS(200)

/* ---- Assembly routines (hx711.S) ---- */

/* Configures SCK (output, low) and DT (input, pull-up) through the registers. */
void hx711_init(void);

/* True when a new sample is ready (DT low). */
bool hx711_ready(void);

/*
 * Clocks out one sample (24-bit two's complement, sign-extended) and selects
 * channel A, gain 128 for the next one. Call only when hx711_ready(). Masks
 * interrupts for about 60 us.
 */
int32_t hx711_read(void);

/* ---- C interface ---- */

/* Configures the pins and waits for the first sample. */
esp_err_t load_cell_init(void);

/* Waits up to timeout for the next sample. ESP_ERR_TIMEOUT if none came. */
esp_err_t load_cell_read_raw(int32_t *raw, TickType_t timeout);

/* Averages samples readings with nothing on the cell and keeps them as zero. */
esp_err_t load_cell_tare(int samples);

/* Convert an existing sample using the current tare and scale. */
float load_cell_raw_to_grams(int32_t raw);

/* Weight above the tare, in grams. */
esp_err_t load_cell_read_grams(float *grams);

/*
 * Sets the scale from a known weight on the cell (after load_cell_tare() with
 * the cell empty). Logs the counts per gram to put in LOAD_CELL_COUNTS_PER_GRAM.
 */
esp_err_t load_cell_calibrate(float known_grams, int samples);
