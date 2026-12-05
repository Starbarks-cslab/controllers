#pragma once

#include <stdint.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"

/* What the user did, posted by the input interrupt handlers. */
typedef enum {
    INPUT_CARD,
    INPUT_ENCODER,
    INPUT_OK,
    INPUT_CANCEL,
} input_kind_t;

typedef struct {
    input_kind_t kind;
    int32_t value; /* encoder steps; unused for the buttons */
} input_event_t;

/* Status of one module, as received over BLE and published over MQTT. */
typedef struct {
    uint8_t module_id;
    int32_t weight_grams;
    uint16_t stock;
} module_status_t;

/* A request for the server. */
typedef enum {
    SERVICE_AUTH,
    SERVICE_PAYMENT,
    SERVICE_EVENT,
    SERVICE_PREFERENCES,
} service_kind_t;

typedef struct {
    service_kind_t kind;
} service_request_t;

/* Queues, created in app_main before any task starts. */
extern QueueHandle_t user_input_queue; /* input_event_t      -> S3-01 */
extern QueueHandle_t data_queue;       /* module_status_t    -> S3-02 */
extern QueueHandle_t service_queue;    /* service_request_t  -> S3-03 */
extern QueueHandle_t module_queue;     /* module_status_t    -> S3-04 */

void user_input_task(void *arg);         /* S3-01 */
void data_dispatcher_task(void *arg);    /* S3-02 */
void service_dispatcher_task(void *arg); /* S3-03 */
void module_receiver_task(void *arg);    /* S3-04 */
void status_logging_task(void *arg);     /* S3-05 */
void self_test_task(void *arg);          /* S3-06 */
