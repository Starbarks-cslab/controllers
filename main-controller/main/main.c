#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "maintenance/maintenance.h"
#include "task_config.h"
#include "tasks.h"

static const char *TAG = "main";

QueueHandle_t user_input_queue;
QueueHandle_t data_queue;
QueueHandle_t service_queue;
QueueHandle_t module_queue;

static QueueHandle_t create_queue(UBaseType_t item_size)
{
    QueueHandle_t queue = xQueueCreate(QUEUE_LENGTH, item_size);
    configASSERT(queue != NULL);
    return queue;
}

static void start_task(TaskFunction_t task, const char *name, uint32_t stack,
                       UBaseType_t priority, BaseType_t core)
{
    BaseType_t created = xTaskCreatePinnedToCore(task, name, stack, NULL, priority, NULL, core);
    configASSERT(created == pdPASS);
}

void app_main(void)
{
    ESP_LOGI(TAG, "main controller starting");

    if (maintenance_requested()) {
        ESP_LOGI(TAG, "test button held, entering maintenance mode");
        start_task(maintenance_task, "maintenance", MAINTENANCE_STACK,
                   MAINTENANCE_PRIORITY, MAINTENANCE_CORE);
        return;
    }

    user_input_queue = create_queue(sizeof(input_event_t));
    data_queue = create_queue(sizeof(module_status_t));
    service_queue = create_queue(sizeof(service_request_t));
    module_queue = create_queue(sizeof(module_status_t));

    start_task(user_input_task, "user_input", USER_INPUT_STACK,
               USER_INPUT_PRIORITY, USER_INPUT_CORE);
    start_task(data_dispatcher_task, "data_dispatch", DATA_DISPATCHER_STACK,
               DATA_DISPATCHER_PRIORITY, DATA_DISPATCHER_CORE);
    start_task(service_dispatcher_task, "service_dispatch", SERVICE_DISPATCHER_STACK,
               SERVICE_DISPATCHER_PRIORITY, SERVICE_DISPATCHER_CORE);
    start_task(module_receiver_task, "module_receiver", MODULE_RECEIVER_STACK,
               MODULE_RECEIVER_PRIORITY, MODULE_RECEIVER_CORE);
    start_task(status_logging_task, "status_logging", STATUS_LOGGING_STACK,
               STATUS_LOGGING_PRIORITY, STATUS_LOGGING_CORE);
    start_task(self_test_task, "self_test", SELF_TEST_STACK,
               SELF_TEST_PRIORITY, SELF_TEST_CORE);
}
