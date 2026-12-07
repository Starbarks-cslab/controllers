#pragma once

#include <stdbool.h>

/*
 * Maintenance mode: runs one numbered test at a time instead of the normal
 * tasks. Entered by holding the test button while the board resets.
 */

/* Highest test number; limited by the single-digit display. */
#define MAINTENANCE_TEST_COUNT 9

/* Configures the test button and returns true if it is being held. */
bool maintenance_requested(void);

void maintenance_task(void *arg);
