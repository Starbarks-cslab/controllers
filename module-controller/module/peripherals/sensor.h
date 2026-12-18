#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SENSOR_STALE_US 500000

typedef struct {
    int32_t mg;
    bool blocked;
    int64_t at_us;
    uint32_t epoch;
    bool valid;
} sensor_snapshot_t;

static inline bool sensor_fresh(sensor_snapshot_t sample, int64_t now)
{
    return sample.valid && now - sample.at_us < SENSOR_STALE_US;
}

static inline void sensor_update(sensor_snapshot_t *latest, int32_t mg, bool blocked, int64_t now)
{
    // Require two consecutive readings after boot or a break in sampling.
    bool baseline = !latest->epoch || now - latest->at_us >= SENSOR_STALE_US;
    *latest = (sensor_snapshot_t){
        .mg = mg, .blocked = blocked, .at_us = now,
        .epoch = latest->epoch + baseline, .valid = !baseline,
    };
}

static inline bool single_capsule_drop(int32_t before, int32_t after, int32_t nominal)
{
    int64_t drop = (int64_t)before - after;
    return drop >= nominal / 2 && drop <= nominal * 3 / 2;
}
