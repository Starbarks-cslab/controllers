#include <assert.h>
#include <stdio.h>

#include "../../main-controller/main/drivers/input_driver.c"

static int levels[17];
static int64_t now;
static sample_t captured[8];
static size_t captured_count;

int gpio_get_level(int pin) { return levels[pin]; }
int64_t esp_timer_get_time(void) { return now; }

BaseType_t xQueueSendFromISR(QueueHandle_t queue, const void *item, BaseType_t *woken)
{
    (void)queue;
    (void)woken;
    captured[captured_count++] = *(const sample_t *)item;
    return pdTRUE;
}

int main(void)
{
    levels[ENCODER_A_GPIO] = levels[ENCODER_B_GPIO] = 1;
    levels[BUTTON_OK_GPIO] = levels[BUTTON_CANCEL_GPIO] = 1;
    initial_sample = read_inputs();
    input_filter_t filter;
    input_filter_init(&filter, 3, false, false, 0);

    const uint8_t phases[] = {1, 0, 2, 3};
    for (size_t i = 0; i < sizeof(phases); ++i) {
        levels[ENCODER_A_GPIO] = phases[i] >> 1;
        levels[ENCODER_B_GPIO] = phases[i] & 1;
        now += 1000;
        input_edge(NULL);
        assert(captured[i].ab == phases[i]);
        assert(captured[i].at_us == now);
        input_filter_result_t result = input_filter_sample(&filter, captured[i].ab,
            captured[i].ok, captured[i].cancel, captured[i].at_us, 200000, 30000);
        assert(result.encoder == (i == 3 ? 1 : 0));
    }

    levels[BUTTON_OK_GPIO] = 0;
    now += 1000;
    input_edge(NULL);
    assert(captured[4].ok && !captured[4].cancel);
    assert(captured[4].at_us == now);
    puts("Input interrupt sampling tests passed");
    return 0;
}
