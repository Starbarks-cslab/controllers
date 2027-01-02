#include <assert.h>
#include <stdint.h>

#include "input_filter.h"

int main(void)
{
    input_filter_t filter;
    int64_t now = 0;
    input_filter_init(&filter, 3, false, false, now);
    const uint8_t bounce[] = {1, 3, 1, 0, 2, 3};
    for (unsigned i = 0; i < sizeof(bounce); ++i) {
        input_filter_result_t result = input_filter_sample(&filter, bounce[i], false, false,
                                                            now += 1000, 200000, 30000);
        assert(result.encoder == (i == 5 ? 1 : 0));
    }

    now += 200000;
    input_filter_sample(&filter, 3, false, false, now, 200000, 30000);
    input_filter_sample(&filter, 1, false, false, now += 1000, 200000, 30000);
    input_filter_sample(&filter, 2, false, false, now += 1000, 200000, 30000);
    input_filter_sample(&filter, 3, false, false, now += 1000, 200000, 30000);
    now += 200000;
    input_filter_sample(&filter, 3, false, false, now, 200000, 30000);

    for (unsigned turn = 0; turn < 4; ++turn) {
        const uint8_t forward[] = {1, 0, 2, 3};
        const uint8_t reverse[] = {2, 0, 1, 3};
        const uint8_t *phases = turn % 2 ? reverse : forward;
        for (unsigned i = 0; i < 4; ++i) {
            input_filter_result_t result = input_filter_sample(&filter, phases[i], false, false,
                                                                now += 1000, 200000, 30000);
            assert(result.encoder == (i < 3 ? 0 : turn % 2 ? -1 : 1));
        }
        now += 200000;
        input_filter_sample(&filter, 3, false, false, now, 200000, 30000);
    }
    return 0;
}
