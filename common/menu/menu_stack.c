#include "menu/menu_stack.h"

esp_err_t menu_stack_push(menu_stack_t *stack, menu_state_t state)
{
    if (!stack || (unsigned int)state >= MENU_STATE_COUNT) return ESP_ERR_INVALID_ARG;
    if (stack->size >= MENU_STACK_CAPACITY) return ESP_ERR_INVALID_STATE;

    stack->states[stack->size++] = state;
    return ESP_OK;
}

esp_err_t menu_stack_pop(menu_stack_t *stack, menu_state_t *state)
{
    if (!stack || !state) return ESP_ERR_INVALID_ARG;
    if (stack->size == 0 || stack->size > MENU_STACK_CAPACITY) return ESP_ERR_INVALID_STATE;

    *state = stack->states[--stack->size];
    return ESP_OK;
}

esp_err_t menu_stack_peek(const menu_stack_t *stack, menu_state_t *state)
{
    if (!stack || !state) return ESP_ERR_INVALID_ARG;
    if (stack->size == 0 || stack->size > MENU_STACK_CAPACITY) return ESP_ERR_INVALID_STATE;

    *state = stack->states[stack->size - 1];
    return ESP_OK;
}

esp_err_t menu_stack_clear(menu_stack_t *stack)
{
    if (!stack) return ESP_ERR_INVALID_ARG;

    stack->size = 0;
    return ESP_OK;
}
