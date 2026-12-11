#pragma once

#include <stdbool.h>

/*
 * Maintenance mode: runs one numbered test at a time instead of the normal
 * tasks. Entered by holding the test button while the board resets.
 */

/*
 * Set to 1 to enter maintenance on every boot, without the button. Useful on
 * the bench; set back to 0 for the normal tasks.
 */
#define MAINTENANCE_ALWAYS 1

/* Highest test number; limited by the single-digit display. */
#define MAINTENANCE_TEST_COUNT 9

/* Configures the test button and returns true if it is being held. */
bool maintenance_requested(void);

void maintenance_task(void *arg);
