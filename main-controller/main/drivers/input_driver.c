#include "input_driver.h"
#include "input_pins.h"
#include "input_state.h"
#include "task_config.h"

#include <stdatomic.h>
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/task.h"

static const char *TAG = "gpio_input";
static QueueHandle_t edges;
static atomic_bool overflow;

typedef struct {
    int64_t at_us;
    uint8_t ab;
    bool ok;
    bool cancel;
} sample_t;

static sample_t read_inputs(void)
{
    return (sample_t){
        .at_us = esp_timer_get_time(),
        .ab = (gpio_get_level(ENCODER_A_GPIO) << 1) | gpio_get_level(ENCODER_B_GPIO),
        .ok = !gpio_get_level(BUTTON_OK_GPIO),
        .cancel = !gpio_get_level(BUTTON_CANCEL_GPIO),
    };
}

static void input_edge(void *arg)
{
    (void)arg;
    sample_t sample = read_inputs();
    BaseType_t woken = pdFALSE;
    if (xQueueSendFromISR(edges, &sample, &woken) != pdTRUE) atomic_store(&overflow, true);
    if (woken) portYIELD_FROM_ISR();
}

static void post(QueueHandle_t queue, input_kind_t kind, int value)
{
    input_event_t event = {.kind = kind, .value = value};
    if (xQueueSend(queue, &event, 0) != pdTRUE) {
        ESP_LOGW(TAG, "User input queue full; event dropped");
    }
}

static void input_task(void *arg)
{
    QueueHandle_t queue = arg;
    sample_t sample = read_inputs();
    encoder_t encoder = {.previous = sample.ab};
    button_t ok = {.raw = sample.ok, .pressed = sample.ok};
    button_t cancel = {.raw = sample.cancel, .pressed = sample.cancel};
    for (;;) {
        bool settling = ok.raw != ok.pressed || cancel.raw != cancel.pressed;
        TickType_t wait = settling ? pdMS_TO_TICKS(20) + 1 : portMAX_DELAY;
        if (xQueueReceive(edges, &sample, wait) != pdTRUE) sample = read_inputs();
        if (atomic_exchange(&overflow, false)) {
            ESP_LOGW(TAG, "GPIO queue overflow; discarding partial inputs");
            xQueueReset(edges);
            sample = read_inputs();
            encoder = (encoder_t){.previous = sample.ab};
            ok = (button_t){.raw = sample.ok, .pressed = sample.ok};
            cancel = (button_t){.raw = sample.cancel, .pressed = sample.cancel};
            continue;
        }
        int direction = encoder_update(&encoder, sample.ab);
        if (direction) post(queue, INPUT_ENCODER, direction);
        if (button_update(&ok, sample.ok, sample.at_us)) post(queue, INPUT_OK, 0);
        if (button_update(&cancel, sample.cancel, sample.at_us)) post(queue, INPUT_CANCEL, 0);
    }
}

esp_err_t input_driver_start(QueueHandle_t queue)
{
    ESP_RETURN_ON_FALSE(queue, ESP_ERR_INVALID_ARG, TAG, "Missing user input queue");
    const gpio_config_t config = {
        .pin_bit_mask = INPUT_GPIO_MASK,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .intr_type = GPIO_INTR_ANYEDGE,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&config), TAG, "Input GPIO configuration");
    esp_err_t err = gpio_install_isr_service(0);
    if (err != ESP_OK && err != ESP_ERR_INVALID_STATE) return err;
    edges = xQueueCreate(32, sizeof(sample_t));
    ESP_RETURN_ON_FALSE(edges, ESP_ERR_NO_MEM, TAG, "Cannot create GPIO edge queue");

    const int pins[] = {ENCODER_A_GPIO, ENCODER_B_GPIO, BUTTON_OK_GPIO, BUTTON_CANCEL_GPIO};
    size_t installed = 0;
    while (installed < sizeof(pins) / sizeof(pins[0])) {
        err = gpio_isr_handler_add(pins[installed], input_edge, NULL);
        if (err != ESP_OK) break;
        ++installed;
    }
    if (err == ESP_OK) {
        if (xTaskCreatePinnedToCore(input_task, "gpio_input", GPIO_INPUT_STACK, queue,
                                    GPIO_INPUT_PRIORITY, NULL, GPIO_INPUT_CORE) == pdPASS)
            return ESP_OK;
        err = ESP_ERR_NO_MEM;
    }
    while (installed) ESP_ERROR_CHECK(gpio_isr_handler_remove(pins[--installed]));
    vQueueDelete(edges);
    return err;
}
