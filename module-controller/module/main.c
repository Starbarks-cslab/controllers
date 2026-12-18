#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "communication/com_init.h"
#include "communication/ble/ble_commands.h"
#include "communication/ble/ble_status.h"
#include "peripherals/ir-sensor/ir_sensor.h"
#include "peripherals/servo/servo.h"
#include "task_config.h"
#include "tasks.h"
#include "tasks/recover.h"

static const char *TAG = "init";
static void sensors_init(void);

void app_main(void)
{
    ESP_LOGI(TAG, "module controller starting");

    sensors_init();
    ESP_ERROR_CHECK(dispenser_task_start());
    ESP_ERROR_CHECK(ble_command_task_start());
    ESP_ERROR_CHECK(ble_status_start());
    comms_init();
    ESP_LOGI(TAG, "Comms init complete");
    BaseType_t status = xTaskCreate(module_status_task, "module_status", MODULE_STATUS_STACK,
                                    NULL, MODULE_STATUS_PRIORITY, NULL);
    ESP_ERROR_CHECK(status == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    BaseType_t created = xTaskCreate(recover_task, "recover", RECOVER_STACK, NULL,
                                     RECOVER_PRIORITY, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_LOGI(TAG, "Module controller init complete");
}

static void sensors_init(void)
{
    esp_err_t ir = ir_sensor_init();
    esp_err_t servo = servo_init();
    if (ir != ESP_OK || servo != ESP_OK) {
        ESP_LOGE(TAG, "Dispensing disabled: IR=%s servo=%s", esp_err_to_name(ir), esp_err_to_name(servo));
        return;
    }
    BaseType_t created = xTaskCreate(measure_task, "measure", MEASURE_STACK, NULL,
                                     MEASURE_PRIORITY, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
}

