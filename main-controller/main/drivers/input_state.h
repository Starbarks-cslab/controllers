#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint8_t previous;
    int steps;
} encoder_t;

static inline int encoder_update(encoder_t *encoder, uint8_t ab)
{
    // A full positive detent is 11 -> 01 -> 00 -> 10 -> 11.
    static const int8_t delta[16] = {
         0, -1,  1,  0,
         1,  0,  0, -1,
        -1,  0,  0,  1,
         0,  1, -1,  0,
    };
    uint8_t previous = encoder->previous;
    encoder->previous = ab;
    if ((previous ^ ab) == 3) {
        encoder->steps = 0;
        return 0;
    }
    encoder->steps += delta[(previous << 2) | ab];
    // Both contacts are open at rest: count a whole turn there or drop it, so a
    // missed edge cannot leave a partial count that spoils the next turns.
    if (ab != 3) return 0;
    int direction = encoder->steps / 4;
    encoder->steps = 0;
    return direction;
}

typedef struct {
    bool raw;
    bool pressed;
    int64_t changed_us;
} button_t;

static inline bool button_update(button_t *button, bool down, int64_t now_us)
{
    if (button->raw != down) {
        button->raw = down;
        button->changed_us = now_us;
    }
    if (button->pressed == down || now_us - button->changed_us < 20000) return false;
    button->pressed = down;
    return down;
}
