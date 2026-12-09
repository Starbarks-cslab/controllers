#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "sdkconfig.h"

#include "maintenance/maintenance.h"
#include "task_config.h"
#include "tasks.h"
#include "service/service.h"
#include "wifi/wifi.h"

static const char* TAG = "main";

static const char* WHOAMI = "demo-dispenser";
static const char* DEVICE_KEY = "demo-device-key-32-chars-0123456789";

const machine_snapshot_t *machine_snapshot;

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

/**
 * @brief Current state of the module
 */
module_state_t module_state;

void app_main(void)
{
    ESP_LOGI(TAG, "main controller starting");

    /**
     * In boot, the machine should try to find its configuration from the server
     * before actually starting any work
     */
    module_state = BOOTING;

    esp_err_t err = connect_wifi(CONFIG_MACHINE_WIFI_SSID, CONFIG_MACHINE_WIFI_PASSWORD);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi setup failed: %s", esp_err_to_name(err));
        module_state = BROKEN;
        return;
    }

    api_client_config_t api_client_conf = {
        .base_url = CONFIG_MACHINE_API_BASE_URL,
        .device_id = WHOAMI,
        .device_key = DEVICE_KEY,
        .server_cert_pem = NULL,
#ifdef CONFIG_MACHINE_ALLOW_INSECURE_HTTP
        .allow_insecure_http_for_development = true,
#endif
    };

    machine_snapshot_t *snapshot = NULL;
    int status = 0;
    err = get_machine_snapshot(&snapshot, &status, &api_client_conf);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot load machine configuration: %s (HTTP %d)", esp_err_to_name(err), status);
        module_state = BROKEN;
        return;
    }
    machine_snapshot = snapshot;

    ESP_LOGI(TAG, "Loaded configuration for %s with %u expected modules", WHOAMI, (unsigned)machine_snapshot->module_count);
    ESP_LOGI(TAG, "Machine configuration loaded successfully");

    module_state = WORKING;

    user_input_queue = create_queue(sizeof(input_event_t));
    data_queue = create_queue(sizeof(module_status_t));
    service_queue = create_queue(sizeof(service_request_t));
    module_queue = create_queue(sizeof(module_status_t));

    start_task(user_input_task, "user_input", USER_INPUT_STACK, USER_INPUT_PRIORITY, USER_INPUT_CORE);
    start_task(data_dispatcher_task, "data_dispatch", DATA_DISPATCHER_STACK, DATA_DISPATCHER_PRIORITY, DATA_DISPATCHER_CORE);
    start_task(service_dispatcher_task, "service_dispatch", SERVICE_DISPATCHER_STACK, SERVICE_DISPATCHER_PRIORITY, SERVICE_DISPATCHER_CORE);
    start_task(module_receiver_task, "module_receiver", MODULE_RECEIVER_STACK, MODULE_RECEIVER_PRIORITY, MODULE_RECEIVER_CORE);
    start_task(status_logging_task, "status_logging", STATUS_LOGGING_STACK, STATUS_LOGGING_PRIORITY, STATUS_LOGGING_CORE);
    start_task(self_test_task, "self_test", SELF_TEST_STACK, SELF_TEST_PRIORITY, SELF_TEST_CORE);
}
