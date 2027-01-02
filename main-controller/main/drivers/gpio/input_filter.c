#include "input_filter.h"

void input_filter_init(input_filter_t *filter, uint8_t encoder, bool ok_pressed,
                       bool cancel_pressed, int64_t now)
{
    *filter = (input_filter_t){
        .encoder = encoder,
        .last_edge = now,
        .buttons = {
            {.raw = ok_pressed, .stable = ok_pressed, .changed_at = now},
            {.raw = cancel_pressed, .stable = cancel_pressed, .changed_at = now},
        },
    };
}

static bool button_sample(input_button_filter_t *button, bool pressed,
                          int64_t now, int64_t debounce_us)
{
    if (pressed != button->raw) {
        button->raw = pressed;
        button->changed_at = now;
    }
    if (button->raw != button->stable && now - button->changed_at >= debounce_us) {
        button->stable = button->raw;
        return button->stable;
    }
    return false;
}

input_filter_result_t input_filter_sample(input_filter_t *filter, uint8_t encoder,
                                         bool ok_pressed, bool cancel_pressed,
                                         int64_t now, int64_t idle_us, int64_t debounce_us)
{
    static const int8_t transitions[16] = {
         0, -1,  1,  0,
         1,  0,  0, -1,
        -1,  0,  0,  1,
         0,  1, -1,  0,
    };
    input_filter_result_t result = {0};
    if (now - filter->last_edge >= idle_us) {
        filter->emitted = false;
        filter->steps = 0;
    }
    if (encoder != filter->encoder) {
        int8_t step = transitions[(filter->encoder << 2) | encoder];
        filter->encoder = encoder;
        filter->last_edge = now;
        if (step == 0) {
            filter->steps = 0;
        } else if (!filter->emitted) {
            filter->steps += step;
            if (filter->steps == 4 || filter->steps == -4) {
                result.encoder = filter->steps > 0 ? 1 : -1;
                filter->emitted = true;
                filter->steps = 0;
            }
        }
    }
    result.ok = button_sample(&filter->buttons[0], ok_pressed, now, debounce_us);
    result.cancel = button_sample(&filter->buttons[1], cancel_pressed, now, debounce_us);
    return result;
}
