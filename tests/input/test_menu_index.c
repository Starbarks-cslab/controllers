#include <assert.h>
#include <stdint.h>
#include <stdio.h>

#include "menu_index.h"

int main(void)
{
    assert(menu_index_move(0, -1, 3) == 2);
    assert(menu_index_move(2, 1, 3) == 0);
    assert(menu_index_move(1, 1, 3) == 2);
    assert(menu_index_move(1, -1, 3) == 0);
    assert(menu_index_move(0, 7, 3) == 1);
    assert(menu_index_move(0, -7, 3) == 2);
    assert(menu_index_move(0, INT32_MAX, 3) == 1);
    assert(menu_index_move(0, INT32_MIN, 3) == 1);
    assert(menu_index_move(0, 1, 1) == 0);
    assert(menu_index_move(2, 1, 0) == 2);
    assert(menu_index_move(INT16_MAX, 1, (size_t)INT16_MAX + 1) == 0);
    puts("Menu wraparound tests passed");
    return 0;
}
