#pragma once

#define ENCODER_A_GPIO 13
#define ENCODER_B_GPIO 14
#define BUTTON_OK_GPIO 15
#define BUTTON_CANCEL_GPIO 16

#define INPUT_GPIO_MASK ((1ULL << ENCODER_A_GPIO) | (1ULL << ENCODER_B_GPIO) | \
                         (1ULL << BUTTON_OK_GPIO) | (1ULL << BUTTON_CANCEL_GPIO))
