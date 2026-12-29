#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "state/user_auth.h"

typedef enum {
    INPUT_CARD,
    INPUT_ENCODER,
    INPUT_OK,
    INPUT_CANCEL,
} input_kind_t;

typedef struct {
    input_kind_t kind;
    int32_t value; ///< Encoder steps; unused for other inputs
    char card_identifier[USER_AUTH_CARD_IDENTIFIER_SIZE];
} input_event_t;

/** Starts the rotary encoder and the OK and Cancel buttons. */
esp_err_t input_driver_start(QueueHandle_t queue);

/** Starts the serial commands that stand in for the card reader and controls. */
esp_err_t mock_input_start(QueueHandle_t queue);
