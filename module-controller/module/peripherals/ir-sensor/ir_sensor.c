/* IR break-beam sensor: edge interrupt that queues each beam change. */

#include "ir_sensor.h"

#include <stddef.h>

#include "freertos/queue.h"

#include "esp_check.h"
#include "esp_log.h"
#include "soc/gpio_reg.h"

#define IR_SENSOR_QUEUE_LENGTH 16

static const char *TAG = "ir_sensor";

static QueueHandle_t ir_events;

/*
 * Interrupt handler, in ir_sensor_isr.S: reads the pin, timestamps the edge
 * and sends it to the queue passed as its argument. A full queue drops the
 * edge; ir_sensor_is_blocked() still gives the current state.
 */
void ir_sensor_isr(void *queue);

/* The assembly hard-codes these values: keep them in step. */
_Static_assert(GPIO_IN_REG == 0x6000403C, "GPIO_IN_REG in ir_sensor_isr.S");
_Static_assert(IR_SENSOR_BLOCKED_LEVEL == 1, "IR_BLOCKED_LEVEL in ir_sensor_isr.S");
_Static_assert(queueSEND_TO_BACK == 0, "QUEUE_SEND_TO_BACK in ir_sensor_isr.S");
_Static_assert(sizeof(BaseType_t) == 4, "woken slot in ir_sensor_isr.S");
_Static_assert(offsetof(ir_sensor_event_t, blocked) == 0, "event layout in ir_sensor_isr.S");
_Static_assert(offsetof(ir_sensor_event_t, at_us) == 8, "event layout in ir_sensor_isr.S");
_Static_assert(sizeof(ir_sensor_event_t) == 16, "event layout in ir_sensor_isr.S");

esp_err_t ir_sensor_init(void)
{
    const gpio_config_t io = {
        .pin_bit_mask = 1ULL << IR_SENSOR_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE, /* the module also has its own */
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };

    ir_events = xQueueCreate(IR_SENSOR_QUEUE_LENGTH, sizeof(ir_sensor_event_t));
    ESP_RETURN_ON_FALSE(ir_events != NULL, ESP_ERR_NO_MEM, TAG, "no queue");
    ESP_RETURN_ON_ERROR(gpio_config(&io), TAG, "gpio_config");

    /* Another driver may already have installed the shared ISR service. */
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) {
        return err;
    }
    ESP_RETURN_ON_ERROR(gpio_isr_handler_add(IR_SENSOR_GPIO, ir_sensor_isr, ir_events),
                        TAG, "gpio_isr_handler_add");

    ESP_LOGI(TAG, "GPIO%d, beam %s", IR_SENSOR_GPIO,
             ir_sensor_is_blocked() ? "blocked" : "clear");
    return ESP_OK;
}

bool ir_sensor_wait_event(ir_sensor_event_t *event, TickType_t timeout)
{
    return xQueueReceive(ir_events, event, timeout) == pdTRUE;
}

void ir_sensor_flush(void)
{
    xQueueReset(ir_events);
}

bool ir_sensor_is_blocked(void)
{
    return gpio_get_level(IR_SENSOR_GPIO) == IR_SENSOR_BLOCKED_LEVEL;
}
