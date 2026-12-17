#include "esp_timer.h"
#include "tasks.h"
#include "peripherals/ir-sensor/ir_sensor.h"
#include "peripherals/servo/servo.h"
#include "task_config.h"

static void verify(const dispense_command_t *command);
esp_err_t dispense(uint32_t release_deg, uint32_t load_deg);

void dispenser_task(void *arg)
{
    for (;;) {
        uint32_t request_id;
        ESP_LOGI("dispenser", "Waiting for request");
        if (xTaskNotifyWait(0, UINT32_MAX, &request_id, portMAX_DELAY) != pdTRUE) continue;

    }
}

static void verify(const dispense_command_t *command)
{
    uint32_t entries = 0;
    const char *fault = "noIR";
    while (esp_timer_get_time() - command->armed_us < 9000000) {
        sensor_snapshot_t sample = measure_snapshot();
        if (!sample.valid || sample.epoch != command->before.epoch) {
            fault = "stale";
            break;
        }
        ir_sensor_event_t event;
        while (ir_sensor_wait_event(&event, 0)) {
            if (event.blocked && event.at_us >= command->armed_us) ++entries;
        }
        if (entries > 1) {
            fault = "multiple";
            break;
        }
        if (entries == 1) {
            fault = sample.blocked ? "blocked" : "weight";
            if (!sample.blocked && sample.at_us > command->completed_us &&
                single_capsule_drop(command->before.mg, sample.mg, CONFIG_MODULE_CAPSULE_MG)) {
                fault = NULL;
                break;
            }
        }
        vTaskDelay(1);
    }
    module_complete(command->request_id, fault, entries != 0);
}

esp_err_t dispenser_task_start(void)
{
    BaseType_t created = xTaskCreate(dispenser_task, "dispenser", DISPENSER_STACK, NULL,
                                     DISPENSER_PRIORITY, &dispenser_handle);
    return created == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

bool dispenser_submit(uint32_t request_id)
{
    return dispenser_handle != NULL &&
           xTaskNotify(dispenser_handle, request_id, eSetValueWithOverwrite) == pdPASS;
}

