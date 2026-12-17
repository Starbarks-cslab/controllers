#pragma once

#include "sensor.h"
#include <stddef.h>

#define HIL_LINE_SIZE 128

const char *hil_payload(char *line, size_t length);
bool hil_decode(char *line, size_t length, sensor_frame_t *frame);
int hil_encode(char line[HIL_LINE_SIZE], const char *payload);
