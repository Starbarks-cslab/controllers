#include "esp_timer.h"
#include "tasks.h"
#if !CONFIG_MODULE_USB_HIL
#include "peripherals/ir-sensor/ir_sensor.h"
#endif

static void verify(const dispense_command_t *command)
{
    uint32_t entries = 0;
    const char *fault = "noIR";
    while (esp_timer_get_time() - command->armed_us < 9000000) {
        sensor_snapshot_t s = sensors_snapshot();
        if (!s.valid || s.epoch != command->before.epoch) {
            fault = "stale";
            break;
        }
#if CONFIG_MODULE_USB_HIL
        entries = s.frame.entries - command->before.frame.entries;
#else
        ir_sensor_event_t event;
        while (ir_sensor_wait_event(&event, 0)) {
            if (event.blocked && event.at_us >= command->armed_us) ++entries;
        }
#endif
        if (entries > 1) {
            fault = "multiple";
            break;
        }
        if (entries == 1) {
            fault = s.frame.blocked ? "blocked" : "weight";
            if (!s.frame.blocked && s.at_us > command->completed_us &&
                single_capsule_drop(command->before.frame.mg, s.frame.mg, CONFIG_MODULE_CAPSULE_MG)) {
                fault = NULL;
                break;
            }
        }
        vTaskDelay(1);
    }
    module_complete(command->request_id, fault, entries != 0);
}

void check_dispenser_task(void *arg)
{
    dispense_command_t command;
    for (;;) {
        xQueueReceive(check_queue, &command, portMAX_DELAY);
        verify(&command);
    }
}
