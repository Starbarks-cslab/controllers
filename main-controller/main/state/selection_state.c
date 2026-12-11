#include "selection_state.h"

#include "freertos/FreeRTOS.h"

static portMUX_TYPE selection_lock = portMUX_INITIALIZER_UNLOCKED;
static selection_state_snapshot_t current;

selection_state_snapshot_t selection_state_get(void)
{
    portENTER_CRITICAL(&selection_lock);
    selection_state_snapshot_t snapshot = current;
    portEXIT_CRITICAL(&selection_lock);
    return snapshot;
}

void selection_state_clear(void)
{
    portENTER_CRITICAL(&selection_lock);
    current = (selection_state_snapshot_t){0};
    portEXIT_CRITICAL(&selection_lock);
}
