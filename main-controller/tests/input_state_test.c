#include "input_state.h"
#include <assert.h>

int main(void)
{
    encoder_t encoder = {.previous = 3};
    const uint8_t forward[] = {1, 3, 1, 0, 2, 3};
    for (unsigned i = 0; i < sizeof(forward); ++i)
        assert(encoder_update(&encoder, forward[i]) == (i == 5 ? 1 : 0));
    const uint8_t reverse[] = {2, 0, 1, 3};
    for (unsigned i = 0; i < sizeof(reverse); ++i)
        assert(encoder_update(&encoder, reverse[i]) == (i == 3 ? -1 : 0));
    assert(!encoder_update(&encoder, 1));
    assert(!encoder_update(&encoder, 2));
    assert(!encoder_update(&encoder, 3));
    // A turn with a missed phase must not affect the turns after it.
    for (unsigned turn = 0; turn < 4; ++turn) {
        const uint8_t *phases = turn % 2 ? reverse : forward + 2;
        for (unsigned i = 0; i < 4; ++i)
            assert(encoder_update(&encoder, phases[i]) == (i < 3 ? 0 : turn % 2 ? -1 : 1));
    }

    button_t button = {0};
    assert(!button_update(&button, true, 0));
    assert(!button_update(&button, false, 1000));
    assert(!button_update(&button, true, 2000));
    assert(!button_update(&button, true, 21999));
    assert(button_update(&button, true, 22000));
    assert(!button_update(&button, true, 50000));
    assert(!button_update(&button, false, 60000));
    assert(!button_update(&button, false, 80000));
    assert(!button_update(&button, true, 90000));
    assert(button_update(&button, true, 110000));
    return 0;
}
