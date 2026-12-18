#include "esp_timer.h"
#include "esp_log.h"
#include "peripherals/ir-sensor/ir_sensor.h"
#include "peripherals/load-cell/load_cell.h"
#include "task_config.h"
#include "tasks.h"

static portMUX_TYPE lock = portMUX_INITIALIZER_UNLOCKED;
static sensor_snapshot_t latest;

sensor_snapshot_t measure_snapshot(void)
{
    portENTER_CRITICAL(&lock);
    sensor_snapshot_t sample = latest;
    portEXIT_CRITICAL(&lock);
    sample.valid = sensor_fresh(sample, esp_timer_get_time());
    return sample;
}

const char *measure_fault(sensor_snapshot_t sample)
{
    if (!sample.valid) return "stale";
    if (sample.blocked) return "blocked";
    if (sample.mg < CONFIG_MODULE_CAPSULE_MG / 2) return "empty";
    return NULL;
}

void measure_task(void *arg)
{
    (void)arg;
    bool initialized = false;
    bool tared = false;
    TickType_t last = xTaskGetTickCount();
    for (;;) {
        float grams;
        if (!tared) {
            if (!initialized) initialized = load_cell_init() == ESP_OK;
            tared = initialized && load_cell_tare(5) == ESP_OK;
            if (tared) ESP_LOGI("measure", "Tare complete");
            else ESP_LOGW("measure", "Load cell not ready; retrying");
            last = xTaskGetTickCount();
        }
        bool weighed = tared && load_cell_read_grams(&grams) == ESP_OK;
        bool blocked = ir_sensor_is_blocked();
        portENTER_CRITICAL(&lock);
        if (weighed) {
            sensor_update(&latest, (int32_t)(grams * 1000), blocked, esp_timer_get_time());
        } else {
            latest.blocked = blocked;
        }
        portEXIT_CRITICAL(&lock);
        xTaskDelayUntil(&last, pdMS_TO_TICKS(tared ? MEASURE_PERIOD_MS : 1000));
    }
}
