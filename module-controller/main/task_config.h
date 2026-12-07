#pragma once

/*
 * Task parameters for the module controller (ESP32-C3, single core).
 *
 * PLACEHOLDERS: the report defines the tasks and whether each one is periodic
 * or aperiodic, but not their priorities, stack sizes or periods.
 * Replace these values once the scheduling analysis exists.
 *
 * Stack sizes are in bytes. Higher number = higher priority.
 */

/* C3-01 Sensors (periodic) */
#define SENSORS_PRIORITY         4
#define SENSORS_STACK            4096
#define SENSORS_PERIOD_MS        1000

/* C3-02 Dispenser (aperiodic) */
#define DISPENSER_PRIORITY       6
#define DISPENSER_STACK          4096

/* C3-03 Check Dispenser (aperiodic) */
#define CHECK_DISPENSER_PRIORITY 5
#define CHECK_DISPENSER_STACK    4096

/* C3-04 Built-In Self-Tests (periodic) */
#define SELF_TEST_PRIORITY       2
#define SELF_TEST_STACK          4096
#define SELF_TEST_PERIOD_MS      10000

/* Maintenance mode (periodic); replaces every task above while it runs. */
#define MAINTENANCE_PRIORITY     3
#define MAINTENANCE_STACK        4096
#define MAINTENANCE_PERIOD_MS    20

/* Depth of every inter-task queue. */
#define QUEUE_LENGTH             4
