#include "hil_protocol.h"
#include <assert.h>
#include <string.h>

int main(void)
{
    sensor_frame_t sample;
    char line[HIL_LINE_SIZE] = "@H1 SENSOR 7 36000 0 3 1 1*17\n";
    assert(hil_decode(line, strlen(line), &sample));
    assert(sample.seq == 7 && sample.mg == 36000 && !sample.blocked);
    assert(sample.entries == 3 && sample.servo_id == 1 && sample.reached);
    int n = hil_encode(line, "SERVO 1 1");
    assert((size_t)n == strlen(line) && !strcmp(line, "@H1 SERVO 1 1*5D\n"));
    assert(!hil_decode(line, n, &sample));

    n = hil_encode(line, "SENSOR 4294967295 -10 1 4294967295 0 0");
    assert(hil_decode(line, n, &sample));
    assert(sample.seq == UINT32_MAX && sample.mg == -10 && sample.blocked);
    n = hil_encode(line, "SENSOR 8 30000 0 4 2 1");
    assert(!hil_decode(line, n - 1, &sample));
    line[n - 2] = 'a';
    assert(!hil_decode(line, n, &sample));
    line[n - 2] = 'A';
    line[11] = '9';
    assert(!hil_decode(line, n, &sample));

    const char *invalid[] = {
        "SENSOR 4294967296 0 0 0 0 0",
        "SENSOR 0 2147483648 0 0 0 0",
        "SENSOR 0 0 2 0 0 0",
        "SENSOR 0 0 0 0 0 2",
        "SENSOR 0 0 0 0 0",
        "SENSOR 0 0 0 0 0 1 extra",
        "SENSOR 0 0 0 -1 0 1",
    };
    for (size_t i = 0; i < sizeof(invalid) / sizeof(invalid[0]); ++i) {
        n = hil_encode(line, invalid[i]);
        assert(!hil_decode(line, n, &sample));
    }

    sensor_snapshot_t latest = {0};
    sensor_frame_t frame = {.seq = UINT32_MAX, .entries = 2};
    sensor_accept(&latest, frame, 0);
    assert(!latest.valid);
    frame.seq = 0;
    sensor_accept(&latest, frame, 50000);
    assert(latest.valid && latest.epoch == 1);
    sensor_accept(&latest, frame, 350000);
    frame.seq = UINT32_MAX;
    sensor_accept(&latest, frame, 400000);
    assert(sensor_fresh(latest, 549999) && !sensor_fresh(latest, 550000));
    frame.seq = 1;
    sensor_accept(&latest, frame, 550000);
    assert(!latest.valid && latest.epoch == 2);
    frame.seq++;
    sensor_accept(&latest, frame, 600000);
    assert(latest.valid && latest.epoch == 2);
    frame.seq++;
    frame.entries = 0;
    sensor_accept(&latest, frame, 650000);
    assert(!latest.valid && latest.epoch == 3);
    assert(single_capsule_drop(36000, 30000, 6000));
    assert(!single_capsule_drop(36000, 36000, 6000));
    assert(!single_capsule_drop(36000, 24000, 6000));
    return 0;
}
