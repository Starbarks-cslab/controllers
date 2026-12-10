#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "esp_check.h"
#include "esp_log.h"
#include "sdkconfig.h"
#if CONFIG_COMM_TEST_ENABLED
#include "comm_test.h"
#endif

#include "task_config.h"
#include "tasks.h"
#include "time_sync/time_sync.h"
#include "wifi/wifi.h"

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

#if CONFIG_COMM_TEST_ENABLED
    ESP_LOGI(TAG, "communication test build: the normal tasks are not started");
    comm_test_start(COMM_TEST_ROLE_MODULE);
    return;
#endif

    dispense_queue = create_queue(sizeof(dispense_command_t));
    check_queue = create_queue(sizeof(dispense_command_t));

    start_task(sensors_task, "sensors", SENSORS_STACK, SENSORS_PRIORITY);
    start_task(dispenser_task, "dispenser", DISPENSER_STACK, DISPENSER_PRIORITY);
    start_task(check_dispenser_task, "check_dispenser", CHECK_DISPENSER_STACK, CHECK_DISPENSER_PRIORITY);
    start_task(self_test_task, "self_test", SELF_TEST_STACK, SELF_TEST_PRIORITY);

    ESP_ERROR_CHECK(module_status_init());
    start_task(module_status_task, "module_status", MODULE_STATUS_STACK, MODULE_STATUS_PRIORITY);

    esp_err_t err = connect_wifi(CONFIG_MODULE_WIFI_SSID, CONFIG_MODULE_WIFI_PASSWORD);
    if (err != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi connection failed: %s", esp_err_to_name(err));
    }
    if (wifi_station_is_started()) {
        err = time_sync_init();
        if (err != ESP_OK) {
            ESP_LOGW(TAG, "UTC initialization failed: %s; BLE status remains available",
                     esp_err_to_name(err));
        }
    }
}
