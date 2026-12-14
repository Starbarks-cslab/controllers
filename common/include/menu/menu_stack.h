#pragma once

#include <stddef.h>

#include "esp_err.h"

#define MENU_STACK_CAPACITY 16

typedef enum {
    MENU_STATE_BOOTING,
    MENU_STATE_ERROR,
    MENU_STATE_LOADING,
    MENU_STATE_LOGIN,
    MENU_STATE_SELECTION,
    MENU_STATE_MAINTENANCE,
    MENU_STATE_DISPENSING,
    MENU_STATE_DISPENSING_FAILED,
    MENU_STATE_COUNT,
} menu_state_t;

typedef struct {
    menu_state_t states[MENU_STACK_CAPACITY];
    size_t size;
} menu_stack_t;

esp_err_t menu_stack_push(menu_stack_t *stack, menu_state_t state);
esp_err_t menu_stack_pop(menu_stack_t *stack, menu_state_t *state);
esp_err_t menu_stack_peek(const menu_stack_t *stack, menu_state_t *state);
esp_err_t menu_stack_clear(menu_stack_t *stack);
