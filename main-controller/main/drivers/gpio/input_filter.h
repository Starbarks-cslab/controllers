#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    bool raw;
    bool stable;
    int64_t changed_at;
} input_button_filter_t;

typedef struct {
    uint8_t encoder;
    int8_t steps;
    bool emitted;
    int64_t last_edge;
    input_button_filter_t buttons[2];
} input_filter_t;

typedef struct {
    int8_t encoder;
    bool ok;
    bool cancel;
} input_filter_result_t;

void input_filter_init(input_filter_t *filter, uint8_t encoder, bool ok_pressed, bool cancel_pressed, int64_t now);
input_filter_result_t input_filter_sample(input_filter_t *filter, uint8_t encoder, bool ok_pressed, bool cancel_pressed, int64_t now, int64_t idle_us, int64_t debounce_us);
