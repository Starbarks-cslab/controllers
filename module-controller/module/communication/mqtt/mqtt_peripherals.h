#pragma once

#include <stdbool.h>

/* Publishes the peripheral report when it changed, when the broker connection
 * was re-established, and every 30 s. Call periodically from one task. */
void mqtt_peripherals_report(bool load_cell_connected);
