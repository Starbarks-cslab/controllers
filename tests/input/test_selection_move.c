#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "../../main-controller/main/state/machine_state.c"

void test_log(const char *tag, const char *format, ...)
{
    (void)tag;
    (void)format;
}

size_t strlcpy(char *destination, const char *source, size_t size)
{
    size_t length = strlen(source);
    if (size) {
        size_t copied = length < size - 1 ? length : size - 1;
        memcpy(destination, source, copied);
        destination[copied] = '\0';
    }
    return length;
}

int main(void)
{
    machine_state_set_phase(MACHINE_PHASE_SELECTION, NULL);
    machine_state_move(-1, 2);
    machine_state_snapshot_t state = machine_state_get();
    assert(state.selected_index == 1);
    machine_state_move(1, 2);
    state = machine_state_get();
    assert(state.selected_index == 0);
    machine_state_move(-1, 2);
    state = machine_state_get();
    assert(state.selected_index == 1);
    machine_state_move(1, 1);
    state = machine_state_get();
    assert(state.selected_index == 0);
    machine_state_move(-1, 1);
    state = machine_state_get();
    assert(state.selected_index == 0);

    machine_state_set_phase(MACHINE_PHASE_ADMIN_MENU, NULL);
    state = machine_state_get();
    assert(state.selected_index == 0);
    machine_state_move(-1, MACHINE_ADMIN_OPTION_COUNT);
    state = machine_state_get();
    assert(state.selected_index == 2);
    puts("Selection movement tests passed");
    return 0;
}
