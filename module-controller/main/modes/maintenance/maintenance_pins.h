#pragma once

#include "driver/gpio.h"
#include "hal/adc_types.h"

/*
 * Pins of the maintenance circuit. GPIO2, 8 and 9 are boot strapping pins and
 * GPIO18/19 are the USB port, so none of them is used.
 */

/* Test button to GND, internal pull-up. */
#define MAINTENANCE_BUTTON_GPIO GPIO_NUM_1

/* Potentiometer wiper: GPIO0 is ADC1 channel 0. */
#define POT_ADC_CHANNEL         ADC_CHANNEL_0

/* Servo signal. */
#define SERVO_GPIO              GPIO_NUM_10

/* Display segments a to g, each through a resistor (common anode: low = lit). */
#define SEGMENT_A_GPIO          GPIO_NUM_3
#define SEGMENT_B_GPIO          GPIO_NUM_4
#define SEGMENT_C_GPIO          GPIO_NUM_5
#define SEGMENT_D_GPIO          GPIO_NUM_6
#define SEGMENT_E_GPIO          GPIO_NUM_7
#define SEGMENT_F_GPIO          GPIO_NUM_20
#define SEGMENT_G_GPIO          GPIO_NUM_21
