#include "sensor.h"
#include <assert.h>

int main(void)
{
    sensor_snapshot_t sample = {0};
    sensor_update(&sample, 36000, false, 0);
    assert(!sample.valid);
    sensor_update(&sample, 36000, true, 100000);
    assert(sample.valid && sample.blocked && sample.epoch == 1);
    assert(sensor_fresh(sample, 599999) && !sensor_fresh(sample, 600000));
    sensor_update(&sample, 30000, false, 600000);
    assert(!sample.valid && sample.epoch == 2);
    sensor_update(&sample, 30000, false, 700000);
    assert(sample.valid && !sample.blocked && sample.epoch == 2);
    assert(single_capsule_drop(36000, sample.mg, 6000));
    assert(!single_capsule_drop(36000, 36000, 6000));
    assert(!single_capsule_drop(36000, 24000, 6000));
    return 0;
}
