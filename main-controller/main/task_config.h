/** 
 * @brief Task parameters for the main controller 
 * @file task_config.h
 */
#pragma once

/* Controller state machine */
#define MACHINE_STATE_PRIORITY      7
#define MACHINE_STATE_STACK         4096

/* Identity refresh (periodic) */
#define IDENTITY_PRIORITY           3
#define IDENTITY_STACK              8192
#define IDENTITY_CORE               0
#define IDENTITY_REFRESH_PERIOD_MS  60000
#define IDENTITY_RETRY_PERIOD_MS    10000

/* S3-01 User Input (aperiodic) */
#define USER_INPUT_PRIORITY         6
#define USER_INPUT_STACK            4096
#define USER_INPUT_CORE             1

/* S3-02 Data Dispatcher (aperiodic) */
#define DATA_DISPATCHER_PRIORITY    4
#define DATA_DISPATCHER_STACK       4096
#define DATA_DISPATCHER_CORE        0

/* Machine status publishing (periodic) */
#define STATUS_PUBLISH_PRIORITY     4
#define STATUS_PUBLISH_STACK        8192
#define STATUS_PUBLISH_CORE         0
#define STATUS_PUBLISH_PERIOD_MS    30000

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
