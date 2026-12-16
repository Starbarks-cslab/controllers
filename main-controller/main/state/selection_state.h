#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

typedef struct {
    int16_t selected_index; ///< Index of the selected capsule
    bool has_selection; ///< Indicates if a capsule has been selected
    size_t module_count;
    char module_id[33];
    char flavor_id[64];
    char message[96];
    double weight_grams;
    bool available;
    bool pending;
    bool success;
    bool error;
} selection_state_snapshot_t;

typedef enum {
    SELECTION_INFO,
    SELECTION_PENDING,
    SELECTION_SUCCESS,
    SELECTION_ERROR,
} selection_feedback_t;

selection_state_snapshot_t selection_state_get(void);

void selection_state_next(void);
void selection_state_prev(void);
void selection_state_move(int32_t steps);
void selection_state_message(const char *message, selection_feedback_t feedback);

void selection_state_set(int16_t selected_index);
void selection_state_cancel(void);

void selection_state_clear(void);