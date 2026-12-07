#pragma once

/*
 * Task parameters for the main controller (ESP32-S3, dual core).
 *
 * PLACEHOLDERS: the report defines the tasks and whether each one is periodic
 * or aperiodic, but not their priorities, stack sizes, periods or cores.
 * Replace these values once the scheduling analysis exists.
 *
 * Stack sizes are in bytes. Higher number = higher priority.
 * Core 0 also runs the Wi-Fi and BLE stacks, so the communication tasks sit
 * there and the rest on core 1.
 */

/* S3-01 User Input (aperiodic) */
#define USER_INPUT_PRIORITY         6
#define USER_INPUT_STACK            4096
#define USER_INPUT_CORE             1

/* S3-02 Data Dispatcher (aperiodic) */
#define DATA_DISPATCHER_PRIORITY    4
#define DATA_DISPATCHER_STACK       4096
#define DATA_DISPATCHER_CORE        0

/* S3-03 Service Dispatcher (aperiodic) */
#define SERVICE_DISPATCHER_PRIORITY 4
#define SERVICE_DISPATCHER_STACK    4096
#define SERVICE_DISPATCHER_CORE     0

/* S3-04 Module Receiver (aperiodic) */
#define MODULE_RECEIVER_PRIORITY    5
#define MODULE_RECEIVER_STACK       4096
#define MODULE_RECEIVER_CORE        0

/* S3-05 Status and Logging (periodic) */
#define STATUS_LOGGING_PRIORITY     3
#define STATUS_LOGGING_STACK        4096
#define STATUS_LOGGING_CORE         1
#define STATUS_LOGGING_PERIOD_MS    1000

/* S3-06 Built-In Self-Tests (periodic) */
#define SELF_TEST_PRIORITY          2
#define SELF_TEST_STACK             4096
#define SELF_TEST_CORE              1
#define SELF_TEST_PERIOD_MS         10000

/* Maintenance mode (periodic); replaces every task above while it runs. */
#define MAINTENANCE_PRIORITY        3
#define MAINTENANCE_STACK           4096
#define MAINTENANCE_CORE            1
#define MAINTENANCE_PERIOD_MS       20

/* Depth of every inter-task queue. */
#define QUEUE_LENGTH                8
