#pragma once

#include <stdbool.h>
#include <stdint.h>

#define SENSOR_STALE_US 500000

typedef struct {
    uint32_t seq;
    int32_t mg;
    bool blocked;
    uint32_t entries;
    uint32_t servo_id;
    bool reached;
} sensor_frame_t;

typedef struct {
    sensor_frame_t frame;
    int64_t at_us;
    uint32_t epoch;
    bool valid;
} sensor_snapshot_t;

static inline bool sensor_fresh(sensor_snapshot_t sample, int64_t now)
{
    return sample.valid && now - sample.at_us < SENSOR_STALE_US;
}

static inline void sensor_accept(sensor_snapshot_t *latest, sensor_frame_t frame, int64_t now)
{
    // A new stream needs two advancing frames. Never bridge a gap mid-cycle.
    bool baseline = !latest->epoch || now - latest->at_us >= SENSOR_STALE_US;
    if (!baseline && (int32_t)(frame.seq - latest->frame.seq) <= 0) return;
    baseline |= (int32_t)(frame.entries - latest->frame.entries) < 0;
    *latest = (sensor_snapshot_t){
        .frame = frame, .at_us = now,
        .epoch = latest->epoch + baseline, .valid = !baseline,
    };
}

static inline bool single_capsule_drop(int32_t before, int32_t after, int32_t nominal)
{
    int64_t drop = (int64_t)before - after;
    return drop >= nominal / 2 && drop <= nominal * 3 / 2;
}
