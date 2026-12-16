#pragma once

#include <stddef.h>

typedef enum { INVALID, ANGLE, DISPENSE, TARE } command_kind_t;

typedef struct {
    command_kind_t kind;
    int angle;
} command_t;

command_t parse_command(const char *data, size_t length);
