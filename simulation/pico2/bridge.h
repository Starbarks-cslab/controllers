#pragma once

#include "sensor.h"

// The physical C3 consumes one probe and five tare samples before measuring.
enum { EMPTY_READS = 6, COUNTS_PER_GRAM = 215 };

static inline uint32_t hx_word(int32_t mg, unsigned reads)
{
    if (reads < EMPTY_READS) return 0;
    int64_t scaled = (int64_t)mg * COUNTS_PER_GRAM;
    int64_t raw = (scaled + (scaled < 0 ? -500 : 500)) / 1000;
    if (raw > 8388607) raw = 8388607;
    if (raw < -8388608) raw = -8388608;
    return (uint32_t)raw << 8;
}

static inline bool servo_transition(uint32_t us, bool *extended)
{
    if (*extended && us >= 400 && us <= 600) {
        *extended = false;
        return true;
    }
    if (!*extended && us >= 1400 && us <= 1600) {
        *extended = true;
        return true;
    }
    return false;
}

static inline uint32_t missed_entries(sensor_frame_t previous, sensor_frame_t next)
{
    uint32_t entries = next.entries - previous.entries;
    return entries && next.blocked ? entries - 1 : entries;
}
