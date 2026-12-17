#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "communication/com_init.h"
#include "peripherals/ir-sensor/ir_sensor.h"
#include "peripherals/load-cell/load_cell.h"
#include "peripherals/servo/servo.h"
#include "task_config.h"
#include "tasks/recover.h"

static const char *TAG = "init";
static void sensors_init(void);

void app_main(void)
{
    ESP_LOGI(TAG, "module controller starting");

    sensors_init();
    comms_init();
    ESP_LOGI(TAG, "Comms init complete");
    BaseType_t created = xTaskCreate(recover_task, "recover", RECOVER_STACK, NULL,
                                     RECOVER_PRIORITY, NULL);
    ESP_ERROR_CHECK(created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM);
    ESP_LOGI(TAG, "Module controller init complete (init only)");
}

static void sensors_init(void)
{
    ESP_ERROR_CHECK_WITHOUT_ABORT(ir_sensor_init());
    ESP_ERROR_CHECK_WITHOUT_ABORT(servo_init());
    ESP_ERROR_CHECK_WITHOUT_ABORT(load_cell_init());
    ESP_LOGI(TAG, "Sensors init complete");
}

