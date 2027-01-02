#pragma once

#include <stddef.h>
#include <stdint.h>

static inline int16_t menu_index_move(int16_t selected, int32_t steps, size_t count)
{
    if (count == 0) return selected;
    int64_t index = ((int64_t)selected + steps) % (int64_t)count;
    if (index < 0) index += (int64_t)count;
    return (int16_t)index;
}
