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
