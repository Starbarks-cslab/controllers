#include "esp_timer.h"
#include "esp_log.h"
#include <inttypes.h>
#include "tasks.h"
#include "operation.h"
#include "peripherals/ir-sensor/ir_sensor.h"
#include "peripherals/servo/servo.h"
#include "task_config.h"

static TaskHandle_t dispenser_handle;

typedef struct {
    uint32_t request_id;
    sensor_snapshot_t before;
    int64_t armed_us;
    int64_t completed_us;
} dispense_command_t;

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
            if (!sample.blocked && !ir_sensor_is_blocked() && sample.at_us > command->completed_us &&
                single_capsule_drop(command->before.mg, sample.mg, CONFIG_MODULE_CAPSULE_MG)) {
                fault = NULL;
                break;
            }
        }
        vTaskDelay(1);
    }
    module_complete(command->request_id, fault, entries != 0);
}

static void dispenser_task(void *arg)
{
    (void)arg;
    for (;;) {
        dispense_command_t command = {0};
        if (xTaskNotifyWait(0, UINT32_MAX, &command.request_id, portMAX_DELAY) != pdTRUE) continue;
        command.before = measure_snapshot();
        const char *fault = measure_fault(command.before);
        if (fault) {
            module_complete(command.request_id, fault, false);
            continue;
        }
        ir_sensor_flush();
        command.armed_us = esp_timer_get_time();
        if (ir_sensor_is_blocked()) {
            module_complete(command.request_id, "blocked", false);
            continue;
        }
        ESP_LOGI("dispenser", "Dispensing request=%" PRIu32, command.request_id);
        esp_err_t err = dispense(SERVO_RELEASE_DEG, SERVO_LOAD_DEG);
        if (err != ESP_OK) {
            ESP_LOGE("dispenser", "Motion failed: %s", esp_err_to_name(err));
            module_complete(command.request_id, "motion", false);
            continue;
        }
        command.completed_us = esp_timer_get_time();
        verify(&command);
    }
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
           xTaskNotify(dispenser_handle, request_id, eSetValueWithoutOverwrite) == pdPASS;
}

