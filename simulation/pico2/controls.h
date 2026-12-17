#pragma once

#include <stdbool.h>
#include <stdint.h>
#include <string.h>

enum { ENC_A = 6, ENC_B = 7, OK_PIN = 8, CANCEL_PIN = 9 };
#define CONTROL_MASK ((1u << ENC_A) | (1u << ENC_B) | (1u << OK_PIN) | (1u << CANCEL_PIN))

typedef struct {
    uint64_t start_us;
    unsigned pin;
} control_t;

static inline bool control_start(control_t *control, const char *payload, uint64_t now)
{
    if (control->pin) return false;
    if (!strcmp(payload, "INPUT NEXT")) control->pin = ENC_A;
    else if (!strcmp(payload, "INPUT PREV")) control->pin = ENC_B;
    else if (!strcmp(payload, "INPUT OK")) control->pin = OK_PIN;
    else if (!strcmp(payload, "INPUT CANCEL")) control->pin = CANCEL_PIN;
    else return false;
    control->start_us = now;
    return true;
}

// Only drive low; the S3 pull-ups supply the released levels.
static inline uint32_t control_low_mask(control_t *control, uint64_t now)
{
    if (!control->pin) return 0;
    uint64_t elapsed = now - control->start_us;
    if (control->pin == OK_PIN || control->pin == CANCEL_PIN) {
        if (elapsed < 60000) return 1u << control->pin;
        if (elapsed < 110000) return 0;
    } else {
        unsigned other = control->pin == ENC_A ? ENC_B : ENC_A;
        if (elapsed < 5000) return 1u << control->pin;
        if (elapsed < 10000) return (1u << ENC_A) | (1u << ENC_B);
        if (elapsed < 15000) return 1u << other;
        if (elapsed < 20000) return 0;
    }
    control->pin = 0;
    return 0;
}
