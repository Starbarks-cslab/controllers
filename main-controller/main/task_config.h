/** 
 * @brief Task parameters for the main controller 
 * @file task_config.h
 */
#pragma once

/* Controller state machine */
#define MACHINE_STATE_PRIORITY      7
#define MACHINE_STATE_STACK         4096

#define NETWORK_CORE                0

/* S3-01 User Input (aperiodic) */
#define USER_INPUT_PRIORITY         6
#define USER_INPUT_STACK            8192
#define USER_INPUT_CORE             NETWORK_CORE

/* Development serial input */
#define MOCK_INPUT_PRIORITY         5
#define MOCK_INPUT_STACK            4096
#define MOCK_INPUT_CORE             1

/* Demo login (stands in for the NFC reader) */
#define DEMO_LOGIN_PRIORITY         5
#define DEMO_LOGIN_STACK            3072
#define DEMO_LOGIN_CORE             1

/* S3-02 Data Dispatcher (aperiodic) */
#define DATA_DISPATCHER_PRIORITY    4
#define DATA_DISPATCHER_STACK       8192
#define DATA_DISPATCHER_CORE        NETWORK_CORE

#define MACHINE_STATUS_REPORT_PERIOD_MS 30000

/* S3-04 Module Receiver (aperiodic) */
#define MODULE_RECEIVER_PRIORITY    5
#define MODULE_RECEIVER_STACK       4096
#define MODULE_RECEIVER_CORE        NETWORK_CORE

/* S3-05 Status and Logging (periodic) */
#define STATUS_LOGGING_PRIORITY     3
#define STATUS_LOGGING_STACK        4096
#define STATUS_LOGGING_CORE         1
#define STATUS_LOGGING_PERIOD_MS    1000
#define DISPLAY_UPDATE_PERIOD_MS    100

/* S3-06 Built-In Self-Tests (periodic) */
#define SELF_TEST_PRIORITY          2
#define SELF_TEST_STACK             4096
#define SELF_TEST_CORE              1
#define SELF_TEST_PERIOD_MS         10000

/* Depth of every inter-task queue. */
#define QUEUE_LENGTH                8
