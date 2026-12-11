#pragma once

/*
 * Communication test: sends the protocol's messages to the broker and the
 * server in a loop, without any sensor or actuator. Not part of the product;
 * it replaces the normal tasks when CONFIG_COMM_TEST_ENABLED is set.
 */

typedef enum {
    COMM_TEST_ROLE_MAIN,   /* mainStatus and operationEvent, as main-controller */
    COMM_TEST_ROLE_MODULE, /* moduleStatus, as module-controller */
} comm_test_role_t;

/* Starts the test task and returns. */
void comm_test_start(comm_test_role_t role);
