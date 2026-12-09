#include <stdio.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "sdkconfig.h"

#include "state/machine_state.h"
#include "tunnel/reverse_test_tunnel.h"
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
QueueHandle_t machine_state_queue;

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

static void report_startup_failure(const char *description, esp_err_t err)
{
    char reason[MACHINE_STATE_REASON_SIZE];
    int length = snprintf(reason, sizeof(reason), "%s: %s", description, esp_err_to_name(err));
    if (length < 0 || (size_t)length >= sizeof(reason)) {
        ESP_LOGE(TAG, "Cannot format startup failure reason");
        abort();
    }
    ESP_ERROR_CHECK(machine_state_report_failure(reason));
}

void app_main(void)
{
    ESP_LOGI(TAG, "main controller starting");

    // Machine state task must be started before any other tasks that depend on it
    // Also it'll be used for recovery so it must be started before wifi and etc
    machine_state_queue = create_queue(sizeof(machine_state_message_t));
    start_task(machine_state_task, "machine_state", MACHINE_STATE_STACK, MACHINE_STATE_PRIORITY, tskNO_AFFINITY);
    start_task(status_logging_task, "status_logging", STATUS_LOGGING_STACK, STATUS_LOGGING_PRIORITY, STATUS_LOGGING_CORE);

    esp_err_t err = connect_wifi(CONFIG_MACHINE_WIFI_SSID, CONFIG_MACHINE_WIFI_PASSWORD);
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Wi-Fi setup failed: %s", esp_err_to_name(err));
        report_startup_failure("Wi-Fi setup failed", err);
        return;
    }

    start_task(self_test_task, "self_test", SELF_TEST_STACK, SELF_TEST_PRIORITY, SELF_TEST_CORE);

#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    err = reverse_test_tunnel_start();
    if (err != ESP_OK) {
        ESP_LOGE(TAG, "Cannot start reverse test tunnel: %s", esp_err_to_name(err));
        report_startup_failure("Test tunnel failed", err);
        return;
    }
#endif

    api_client_config_t api_client_conf = {
#ifdef CONFIG_MACHINE_REVERSE_TEST_TUNNEL
        .base_url = "http://127.0.0.1:18081",
#else
        .base_url = CONFIG_MACHINE_API_BASE_URL,
#endif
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
        report_startup_failure("Configuration load failed", err);
        return;
    }
    machine_snapshot = snapshot;

    ESP_LOGI(TAG, "Loaded configuration for %s with %u expected modules", WHOAMI, (unsigned)machine_snapshot->module_count);
    ESP_LOGI(TAG, "Machine configuration loaded successfully");

    user_input_queue = create_queue(sizeof(input_event_t));
    data_queue = create_queue(sizeof(module_status_t));
    service_queue = create_queue(sizeof(service_request_t));
    module_queue = create_queue(sizeof(module_status_t));

    start_task(user_input_task, "user_input", USER_INPUT_STACK, USER_INPUT_PRIORITY, USER_INPUT_CORE);
    start_task(data_dispatcher_task, "data_dispatch", DATA_DISPATCHER_STACK, DATA_DISPATCHER_PRIORITY, DATA_DISPATCHER_CORE);
    start_task(service_dispatcher_task, "service_dispatch", SERVICE_DISPATCHER_STACK, SERVICE_DISPATCHER_PRIORITY, SERVICE_DISPATCHER_CORE);
    start_task(module_receiver_task, "module_receiver", MODULE_RECEIVER_STACK, MODULE_RECEIVER_PRIORITY, MODULE_RECEIVER_CORE);
    ESP_ERROR_CHECK(machine_state_send_event(MACHINE_EVENT_BOOT_COMPLETE));
}
