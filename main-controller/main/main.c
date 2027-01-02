#include <stdio.h>
#include <stdlib.h>

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "esp_log.h"
#include "sdkconfig.h"

#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "service/service.h"
#include "time_sync/time_sync.h"
#include "ble/ble.h"
#include "mqtt/mqtt.h"
#include "task_config.h"
#include "tasks.h"
#include "tunnel/reverse_test_tunnel.h"
#include "wifi/wifi.h"

static const char* TAG = "main";

QueueHandle_t user_input_queue;
QueueHandle_t data_queue;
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

static void on_module_status(const ble_module_message_t *message)
{
    if (xQueueSend(module_queue, message, 0) != pdTRUE) {
        ESP_LOGW(TAG, "Module queue full; BLE status dropped");
    }
}

static bool start_network(void)
{
    esp_err_t wifi_err = connect_wifi(CONFIG_MACHINE_WIFI_SSID, CONFIG_MACHINE_WIFI_PASSWORD);
    if (wifi_err != ESP_OK && !wifi_station_is_started()) {
        ESP_LOGE(TAG, "Wi-Fi setup failed: %s", esp_err_to_name(wifi_err));
        report_startup_failure("Wi-Fi setup failed", wifi_err);
        return false;
    }

#if CONFIG_MACHINE_REVERSE_TEST_TUNNEL
    esp_err_t tunnel_err = reverse_test_tunnel_listen();
    if (tunnel_err != ESP_OK) {
        report_startup_failure("Test tunnel listener setup failed", tunnel_err);
        return false;
    }
#endif

    esp_err_t err = mqtt_init();
    if (err != ESP_OK) {
        report_startup_failure("MQTT setup failed", err);
        return false;
    }
    err = ble_init(on_module_status);
    if (err != ESP_OK) {
        report_startup_failure("BLE setup failed", err);
        return false;
    }

    start_task(self_test_task, "self_test", SELF_TEST_STACK, SELF_TEST_PRIORITY, SELF_TEST_CORE);
    if (wifi_err != ESP_OK) {
        ESP_LOGW(TAG, "Wi-Fi connection failed: %s; waiting for recovery", esp_err_to_name(wifi_err));
    }
    return true;
}

void app_main(void)
{
    ESP_LOGI(TAG, "main controller starting");

    // Machine state task must be started before any other tasks that depend on it
    // Also it'll be used for recovery so it must be started before wifi and etc
    machine_state_queue = create_queue(sizeof(machine_state_message_t));
    start_task(machine_state_task, "machine_state", MACHINE_STATE_STACK, MACHINE_STATE_PRIORITY, tskNO_AFFINITY);
    start_task(status_logging_task, "status_logging", STATUS_LOGGING_STACK, STATUS_LOGGING_PRIORITY, STATUS_LOGGING_CORE);

    esp_err_t err = machine_identity_init();
    if (err != ESP_OK) {
        report_startup_failure("Identity setup failed", err);
        return;
    }
    err = service_init();
    if (err != ESP_OK) {
        report_startup_failure("Service setup failed", err);
        return;
    }
    data_queue = create_queue(sizeof(module_status_t));
    module_queue = create_queue(sizeof(ble_module_message_t));
    if (!start_network()) return;
    err = time_sync_init();
    if (err != ESP_OK) {
        report_startup_failure("Time sync setup failed", err);
        return;
    }

    user_input_queue = create_queue(sizeof(input_event_t));

#if CONFIG_MACHINE_GPIO_INPUT
    err = input_driver_start(user_input_queue);
    if (err != ESP_OK) {
        report_startup_failure("Input setup failed", err);
        return;
    }
#endif
#if CONFIG_MACHINE_MOCK_INPUT
    err = mock_input_start(user_input_queue);
    if (err != ESP_OK) {
        report_startup_failure("Mock input setup failed", err);
        return;
    }
#endif
    start_task(data_dispatcher_task, "data_dispatch", DATA_DISPATCHER_STACK, DATA_DISPATCHER_PRIORITY, DATA_DISPATCHER_CORE);
    start_task(module_receiver_task, "module_receiver", MODULE_RECEIVER_STACK, MODULE_RECEIVER_PRIORITY, MODULE_RECEIVER_CORE);
    ESP_ERROR_CHECK(machine_state_send_event(MACHINE_EVENT_BOOT_COMPLETE));
    start_task(user_input_task, "user_input", USER_INPUT_STACK, USER_INPUT_PRIORITY, USER_INPUT_CORE);
}
