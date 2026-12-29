#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "driver/gpio.h"
#include "esp_err.h"

/*
 * IR break-beam on the capsule rail, made of two unmodified IR obstacle
 * modules (HW-201, LM393 comparator) facing each other across the rail. One
 * only supplies the light: its output is not connected. The other senses it
 * and drives this pin; its own IR LED is covered, so light reflected by a
 * capsule cannot reach its receiver. The receiver normally sees the opposite
 * emitter and reports "obstacle" (output low). A capsule passing between them
 * blocks the beam and the output goes high: the reverse of a single module
 * used as a reflective sensor.
 */

#include "../pins.h"

/* Output level while the beam is blocked (a capsule is in the way). */
#define IR_SENSOR_BLOCKED_LEVEL 1

/* One beam change, timestamped in the interrupt. */
typedef struct {
    bool blocked;   /* true: beam just got blocked; false: just cleared */
    int64_t at_us;  /* esp_timer time of the edge */
} ir_sensor_event_t;

/* Configures the GPIO and attaches the interrupt on both edges. */
esp_err_t ir_sensor_init(void);

/* Waits up to timeout for the next beam change. Returns false on timeout. */
bool ir_sensor_wait_event(ir_sensor_event_t *event, TickType_t timeout);

/* Discards events left over from earlier, e.g. before starting a dispense. */
void ir_sensor_flush(void);

/* Current state of the beam, read directly from the pin. */
bool ir_sensor_is_blocked(void);
