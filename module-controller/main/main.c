#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"

#include "maintenance/maintenance.h"
#include "task_config.h"
#include "tasks.h"

static const char *TAG = "main";

QueueHandle_t dispense_queue;
QueueHandle_t check_queue;

static QueueHandle_t create_queue(UBaseType_t item_size)
{
    QueueHandle_t queue = xQueueCreate(QUEUE_LENGTH, item_size);
    configASSERT(queue != NULL);
    return queue;
}

static void start_task(TaskFunction_t task, const char *name, uint32_t stack,
                       UBaseType_t priority)
{
    BaseType_t created = xTaskCreate(task, name, stack, NULL, priority, NULL);
    configASSERT(created == pdPASS);
}

void app_main(void)
{
    ESP_LOGI(TAG, "module controller starting");

    if (maintenance_requested() || MAINTENANCE_ALWAYS) {
        ESP_LOGI(TAG, "entering maintenance mode");
        start_task(maintenance_task, "maintenance", MAINTENANCE_STACK,
                   MAINTENANCE_PRIORITY);
        return;
    }

    dispense_queue = create_queue(sizeof(dispense_command_t));
    check_queue = create_queue(sizeof(dispense_command_t));

    start_task(sensors_task, "sensors", SENSORS_STACK, SENSORS_PRIORITY);
    start_task(dispenser_task, "dispenser", DISPENSER_STACK, DISPENSER_PRIORITY);
    start_task(check_dispenser_task, "check_dispenser", CHECK_DISPENSER_STACK,
               CHECK_DISPENSER_PRIORITY);
    start_task(self_test_task, "self_test", SELF_TEST_STACK, SELF_TEST_PRIORITY);
}
