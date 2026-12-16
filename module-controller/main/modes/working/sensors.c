#include "esp_timer.h"
#include "task_config.h"
#include "tasks.h"

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static sensor_snapshot_t latest;

void sensors_update(sensor_frame_t frame)
{
    portENTER_CRITICAL(&lock);
    sensor_accept(&latest, frame, esp_timer_get_time());
    portEXIT_CRITICAL(&lock);
}

sensor_snapshot_t sensors_snapshot(void)
{
    portENTER_CRITICAL(&lock);
    sensor_snapshot_t sample = latest;
    portEXIT_CRITICAL(&lock);
    sample.valid = sensor_fresh(sample, esp_timer_get_time());
    return sample;
}

const char *sensors_fault(sensor_snapshot_t sample)
{
    if (!sample.valid) return "stale";
    if (sample.frame.blocked) return "blocked";
    if (sample.frame.mg < CONFIG_MODULE_CAPSULE_MG / 2) return "empty";
    return NULL;
}

#if !CONFIG_MODULE_USB_HIL
#include "peripherals/ir-sensor/ir_sensor.h"
#include "peripherals/load-cell/load_cell.h"
#include "peripherals/servo/servo.h"

void peripherals_init(void)
{
    ESP_ERROR_CHECK(ir_sensor_init());
    ESP_ERROR_CHECK(servo_init());
}

bool peripherals_dispense(const dispense_command_t *command)
{
    return dispense(SERVO_RELEASE_DEG, SERVO_LOAD_DEG) == ESP_OK;
}

void sensors_task(void *arg)
{
    while (load_cell_init() != ESP_OK || load_cell_tare(5) != ESP_OK) {
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
    uint32_t seq = 0;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        float grams;
        if (load_cell_read_grams(&grams) == ESP_OK) {
            sensors_update((sensor_frame_t){
                .seq = ++seq, .mg = (int32_t)(grams * 1000),
                .blocked = ir_sensor_is_blocked(),
            });
        }
        xTaskDelayUntil(&last, pdMS_TO_TICKS(SENSORS_PERIOD_MS));
    }
}
#endif
