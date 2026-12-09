#pragma once

#include "driver/gpio.h"

/* Test button to GND, internal pull-up. Not wired yet, so it reads released. */
#define MAINTENANCE_BUTTON_GPIO GPIO_NUM_4
