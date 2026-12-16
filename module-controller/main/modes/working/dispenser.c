#include "esp_timer.h"
#include "tasks.h"
#if !CONFIG_MODULE_USB_HIL
#include "peripherals/ir-sensor/ir_sensor.h"
#endif

void dispenser_task(void *arg)
{
    dispense_command_t command;
    for (;;) {
        xQueueReceive(dispense_queue, &command, portMAX_DELAY);
        sensor_snapshot_t sample = sensors_snapshot();
        const char *fault = sensors_fault(sample);
        if (sample.epoch != command.before.epoch) fault = "stale";
#if !CONFIG_MODULE_USB_HIL
        ir_sensor_flush();
        if (ir_sensor_is_blocked()) fault = "blocked";
#endif
        command.before = sample;
        command.armed_us = esp_timer_get_time();
        if (fault) {
            module_complete(command.request_id, fault, false);
        } else if (!peripherals_dispense(&command)) {
            module_complete(command.request_id, "motion", false);
        } else {
            command.completed_us = esp_timer_get_time();
            if (xQueueSend(check_queue, &command, 0) != pdTRUE)
                module_complete(command.request_id, "queue", false);
        }
    }
}
