#include "operation.h"

#include <inttypes.h>
#include "esp_log.h"
#include "freertos/FreeRTOS.h"

static portMUX_TYPE operation_lock = portMUX_INITIALIZER_UNLOCKED;
static operation_t operation;

operation_admission_t operation_reserve(uint32_t request_id, bool ready)
{
    portENTER_CRITICAL(&operation_lock);
    operation_admission_t result = operation.id ? OPERATION_BUSY :
                                   ready ? OPERATION_ACCEPTED : OPERATION_REJECTED;
    if (result == OPERATION_ACCEPTED) operation.id = request_id;
    portEXIT_CRITICAL(&operation_lock);
    return result;
}

void operation_cancel(uint32_t request_id)
{
    portENTER_CRITICAL(&operation_lock);
    if (operation.id == request_id && !operation.complete) operation = (operation_t){0};
    portEXIT_CRITICAL(&operation_lock);
}

void module_complete(uint32_t request_id, const char *fault, bool detected)
{
    portENTER_CRITICAL(&operation_lock);
    operation = (operation_t){
        .id = request_id, .complete = true, .fault = fault, .detected = detected,
    };
    portEXIT_CRITICAL(&operation_lock);
    ESP_LOGI("operation", "request=%" PRIu32 " result=%s", request_id, fault ? fault : "success");
}

operation_t operation_take_status(void)
{
    portENTER_CRITICAL(&operation_lock);
    operation_t current = operation;
    if (current.complete) operation = (operation_t){0};
    portEXIT_CRITICAL(&operation_lock);
    return current;
}
