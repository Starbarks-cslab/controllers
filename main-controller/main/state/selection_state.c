#include "selection_state.h"

#include <string.h>
#include "ble/ble.h"
#include "freertos/FreeRTOS.h"
#include "machine_identity.h"

static portMUX_TYPE selection_lock = portMUX_INITIALIZER_UNLOCKED;
static selection_state_snapshot_t current;

selection_state_snapshot_t selection_state_get(void)
{
    portENTER_CRITICAL(&selection_lock);
    selection_state_snapshot_t snapshot = current;
    portEXIT_CRITICAL(&selection_lock);
    if (snapshot.has_selection) {
        snapshot.available = ble_module_available(snapshot.module_id, &snapshot.weight_grams)
                             && !snapshot.pending;
    }
    return snapshot;
}

void selection_state_set(int16_t selected_index)
{
    selection_state_snapshot_t next = {0};
    const machine_snapshot_t *snapshot = machine_identity_acquire();
    if (snapshot && selected_index >= 0 && snapshot->module_count <= INT16_MAX &&
        (size_t)selected_index < snapshot->module_count) {
        const machine_module_t *module = &snapshot->modules[selected_index];
        next.module_count = snapshot->module_count;
        next.selected_index = selected_index;
        next.has_selection = strlcpy(next.module_id, module->module_id, sizeof(next.module_id))
                             < sizeof(next.module_id);
        strlcpy(next.flavor_id, module->flavor_id, sizeof(next.flavor_id));
    }
    machine_identity_release();
    if (!next.has_selection) {
        next.error = true;
        strlcpy(next.message, "No valid module", sizeof(next.message));
    }
    portENTER_CRITICAL(&selection_lock);
    current = next;
    portEXIT_CRITICAL(&selection_lock);
}

void selection_state_move(int32_t steps)
{
    selection_state_snapshot_t snapshot = selection_state_get();
    int32_t count = snapshot.module_count;
    if (!count || snapshot.pending) return;
    selection_state_set((snapshot.selected_index + steps % count + count) % count);
}

void selection_state_next(void) { selection_state_move(1); }
void selection_state_prev(void) { selection_state_move(-1); }
void selection_state_cancel(void) { selection_state_clear(); }

void selection_state_message(const char *message, selection_feedback_t feedback)
{
    portENTER_CRITICAL(&selection_lock);
    strlcpy(current.message, message, sizeof(current.message));
    current.pending = feedback == SELECTION_PENDING;
    current.success = feedback == SELECTION_SUCCESS;
    current.error = feedback == SELECTION_ERROR;
    portEXIT_CRITICAL(&selection_lock);
}

void selection_state_clear(void)
{
    portENTER_CRITICAL(&selection_lock);
    current = (selection_state_snapshot_t){0};
    portEXIT_CRITICAL(&selection_lock);
}
