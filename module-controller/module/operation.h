#pragma once

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    uint32_t id;
    bool complete;
    const char *fault;
    bool detected;
} operation_t;

typedef enum {
    OPERATION_ACCEPTED,
    OPERATION_BUSY,
    OPERATION_REJECTED,
} operation_admission_t;

operation_admission_t operation_reserve(uint32_t request_id, bool ready);
void operation_cancel(uint32_t request_id);
void module_complete(uint32_t request_id, const char *fault, bool detected);
operation_t operation_take_status(void);
