#pragma once

#include "driver/gpio.h"
#include "esp_err.h"

#include "../pins.h"
#include "servo_config.h"

/* Dispenser servo (standard hobby servo, 0-180 degrees). */

/* Configures the PWM. Sends no pulses until the first move. */
esp_err_t servo_init(void);

/* Moves the horn to angle_deg (0-180) and waits until it gets there. */
esp_err_t servo_move_to(int angle_deg);

/*
 * Dispenses one capsule: turns counter-clockwise to release_deg so the capsule
 * falls, waits for it to clear, then turns clockwise to load_deg to load the
 * next one. Blocks for the whole movement, so call it from a task.
 * Returns ESP_ERR_INVALID_ARG if an angle is out of range or release_deg is
 * not counter-clockwise from load_deg.
 *
 * Written in RISC-V assembly: see dispense.S.
 */
esp_err_t dispense(int release_deg, int load_deg);
