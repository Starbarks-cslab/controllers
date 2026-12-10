/* Single-digit common-anode 7-segment display on seven GPIOs. */

#include <stdint.h>

#include "driver/gpio.h"
#include "esp_err.h"

#include "maintenance_pins.h"
#include "seven_segment.h"

#define SEGMENT_COUNT 7

static const gpio_num_t segment_gpio[SEGMENT_COUNT] = {
    SEGMENT_A_GPIO, SEGMENT_B_GPIO, SEGMENT_C_GPIO, SEGMENT_D_GPIO,
    SEGMENT_E_GPIO, SEGMENT_F_GPIO, SEGMENT_G_GPIO,
};

/* Lit segments per digit: bit 0 = a ... bit 6 = g. */
static const uint8_t digit_segments[10] = {
    0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F,
};

static void write_segments(uint8_t lit)
{
    for (int i = 0; i < SEGMENT_COUNT; i++) {
        /* Common anode: the GPIO sinks the segment, so low lights it. */
        gpio_set_level(segment_gpio[i], (lit >> i) & 1 ? 0 : 1);
    }
}

void seven_segment_init(void)
{
    gpio_config_t segments = {
        .mode = GPIO_MODE_OUTPUT,
    };

    for (int i = 0; i < SEGMENT_COUNT; i++) {
        segments.pin_bit_mask |= 1ULL << segment_gpio[i];
    }
    write_segments(0); /* latch "off" before the pins become outputs */
    ESP_ERROR_CHECK(gpio_config(&segments));
    write_segments(0);
}

void seven_segment_show(int digit)
{
    write_segments(digit >= 0 && digit <= 9 ? digit_segments[digit] : 0);
}
