#pragma once

#include <stdint.h>
#include <stdbool.h>

typedef struct {
    int16_t selected_index; ///< Index of the selected capsule
    bool has_selection; ///< Indicates if a capsule has been selected
} selection_state_snapshot_t;

selection_state_snapshot_t selection_state_get(void);

void selection_state_next(void);
void selection_state_prev(void);

void selection_state_set(int16_t selected_index);
void selection_state_cancel(void);

void selection_state_clear(void);