#include <assert.h>
#include <stdio.h>

#include "input_filter.h"

#define IDLE_US 200000
#define DEBOUNCE_US 30000

static input_filter_t filter;
static int64_t now;

static input_filter_result_t sample(uint8_t encoder, bool ok, bool cancel, int64_t elapsed)
{
    now += elapsed;
    return input_filter_sample(&filter, encoder, ok, cancel, now, IDLE_US, DEBOUNCE_US);
}

static void reset(bool ok)
{
    now = 0;
    input_filter_init(&filter, 3, ok, false, now);
}

static int cycle(bool forward)
{
    const uint8_t positive[] = {1, 0, 2, 3};
    const uint8_t negative[] = {2, 0, 1, 3};
    const uint8_t *levels = forward ? positive : negative;
    int movement = 0;
    for (int i = 0; i < 4; ++i) {
        input_filter_result_t result = sample(levels[i], false, false, 1000);
        if (i < 3) assert(result.encoder == 0);
        movement += result.encoder;
    }
    return movement;
}

int main(void)
{
    reset(false);
    assert(cycle(true) == 1);
    for (int i = 0; i < 100; ++i) assert(cycle(i % 2 == 0) == 0);
    sample(3, false, false, IDLE_US - 1001);
    assert(cycle(false) == 0);
    sample(3, false, false, IDLE_US);
    assert(cycle(false) == -1);

    reset(false);
    assert(cycle(false) == -1);
    sample(3, false, false, IDLE_US);
    assert(cycle(true) == 1);

    reset(false);
    assert(sample(1, false, false, 1000).encoder == 0);
    assert(sample(3, false, false, 1000).encoder == 0);
    assert(cycle(true) == 1);

    reset(false);
    sample(1, false, false, 1000);
    sample(2, false, false, 1000); /* Invalid two-bit jump discards partial cycle. */
    assert(sample(3, false, false, 1000).encoder == 0);
    assert(sample(1, false, false, 1000).encoder == 0);
    assert(sample(0, false, false, 1000).encoder == 0);
    assert(sample(2, false, false, 1000).encoder == 1);
    assert(sample(3, false, false, 1000).encoder == 0);
    sample(3, false, false, IDLE_US);
    assert(cycle(true) == 1);

    reset(false);
    sample(1, false, false, 1000);
    sample(1, false, false, IDLE_US);
    assert(sample(0, false, false, 1000).encoder == 0);
    assert(sample(2, false, false, 1000).encoder == 0);
    assert(sample(3, false, false, 1000).encoder == 0);

    reset(false);
    assert(cycle(true) == 1);
    sample(3, true, false, 1000);
    assert(sample(3, true, false, DEBOUNCE_US).ok);
    assert(cycle(true) == 0);

    reset(false);
    assert(!sample(3, true, true, 1000).ok);
    sample(3, false, false, 1000);
    sample(3, true, true, 1000);
    input_filter_result_t result = sample(3, true, true, DEBOUNCE_US - 1);
    assert(!result.ok && !result.cancel);
    result = sample(3, true, true, 1);
    assert(result.ok && result.cancel);
    result = sample(3, true, true, IDLE_US);
    assert(!result.ok && !result.cancel);
    sample(3, false, false, 1000);
    sample(3, true, true, 1000); /* Release bounce does not re-arm buttons. */
    result = sample(3, true, true, DEBOUNCE_US);
    assert(!result.ok && !result.cancel);
    sample(3, false, false, 1000);
    sample(3, false, false, DEBOUNCE_US);
    sample(3, true, false, 1000);
    result = sample(3, true, false, DEBOUNCE_US);
    assert(result.ok && !result.cancel);

    reset(true);
    assert(!sample(3, true, false, IDLE_US).ok);
    sample(3, false, false, 1000);
    sample(3, false, false, DEBOUNCE_US);
    sample(3, true, false, 1000);
    assert(sample(3, true, false, DEBOUNCE_US).ok);
    puts("Input filter tests passed");
    return 0;
}
