#include <assert.h>
#include "bridge.h"
#include "controls.h"
#include "hil_protocol.h"

int main(void)
{
    char line[HIL_LINE_SIZE];
    sensor_frame_t loaded, dropped;
    int n = hil_encode(line, "SENSOR 1 36000 0 0 0 1");
    assert(hil_decode(line, n, &loaded));
    for (unsigned i = 0; i < 6; ++i) assert(hx_word(loaded.mg, i) == 0);
    assert(hx_word(loaded.mg, 6) >> 8 == 7740);
    assert(hx_word(-1000, 7) >> 8 == 0xffff29);

    bool extended = false;
    assert(!servo_transition(500, &extended));
    assert(!servo_transition(1000, &extended));
    assert(servo_transition(1499, &extended));
    assert(!servo_transition(1500, &extended));
    assert(servo_transition(499, &extended));

    n = hil_encode(line, "SENSOR 2 30000 0 1 2 1");
    assert(hil_decode(line, n, &dropped));
    assert((hx_word(loaded.mg, 7) - hx_word(dropped.mg, 8)) >> 8 == 1290);
    assert(missed_entries(loaded, dropped) == 1);
    assert(missed_entries(dropped, dropped) == 0);
    dropped.blocked = true;
    assert(missed_entries(loaded, dropped) == 0);

    control_t input = {0};
    n = hil_encode(line, "INPUT NEXT");
    assert(control_start(&input, hil_payload(line, n), 0));
    assert(control_low_mask(&input, 0) == (1u << ENC_A));
    assert(control_low_mask(&input, 5000) == ((1u << ENC_A) | (1u << ENC_B)));
    assert(control_low_mask(&input, 10000) == (1u << ENC_B));
    assert(!control_low_mask(&input, 20000));
    assert(control_start(&input, "INPUT PREV", 20000));
    assert(control_low_mask(&input, 20000) == (1u << ENC_B));
    assert(control_low_mask(&input, 30000) == (1u << ENC_A));
    assert(!control_low_mask(&input, 40000));
    assert(control_start(&input, "INPUT OK", 40000));
    assert(!control_start(&input, "INPUT CANCEL", 40001));
    assert(control_low_mask(&input, 99999) == (1u << OK_PIN));
    assert(!control_low_mask(&input, 100000));
    assert(!control_low_mask(&input, 150000));
    assert(control_start(&input, "INPUT CANCEL", 150000));
    assert(control_low_mask(&input, 150000) == (1u << CANCEL_PIN));
    assert(!control_low_mask(&input, 260000));
    assert(!control_start(&input, "INPUT UNKNOWN", 260000));
    return 0;
}
