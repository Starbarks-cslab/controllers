#include "input_driver.h"
#include "input_pins.h"
#include "gpio/input_filter.h"
#include "task_config.h"

#include <inttypes.h>
#include <stdatomic.h>
#include "driver/gpio.h"
#include "esp_check.h"
#include "esp_timer.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "gpio_input";
static QueueHandle_t edges;
static atomic_bool overflow;

typedef struct {
    int64_t at_us;
    uint8_t ab;
    bool ok;
    bool cancel;
} sample_t;

static sample_t initial_sample;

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
    } else {
        const char *name = kind == INPUT_ENCODER ? "encoder" : kind == INPUT_OK ? "OK" : "CANCEL";
        ESP_LOGI(TAG, "Queued %s input value=%d", name, value);
    }
}

static void input_task(void *arg)
{
    QueueHandle_t queue = arg;
    sample_t sample = initial_sample;
    input_filter_t filter;
    input_filter_init(&filter, sample.ab, sample.ok, sample.cancel, sample.at_us);
#if CONFIG_MACHINE_GPIO_INPUT_DIAGNOSTICS
    uint32_t encoder_edges = 0;
    uint32_t invalid_edges = 0;
    int64_t last_report = sample.at_us;
    ESP_LOGI(TAG, "Encoder diagnostics enabled; initial CLK=%u DT=%u",
             (unsigned)(sample.ab >> 1), (unsigned)(sample.ab & 1));
#endif
    for (;;) {
        bool settling = filter.buttons[0].raw != filter.buttons[0].stable ||
                        filter.buttons[1].raw != filter.buttons[1].stable;
        TickType_t wait = settling ? pdMS_TO_TICKS(CONFIG_MACHINE_BUTTON_DEBOUNCE_MS) + 1 : portMAX_DELAY;
#if CONFIG_MACHINE_GPIO_INPUT_DIAGNOSTICS
        if (encoder_edges && wait > pdMS_TO_TICKS(100) + 1) wait = pdMS_TO_TICKS(100) + 1;
#endif
        if (xQueueReceive(edges, &sample, wait) != pdTRUE) sample = read_inputs();
        if (atomic_exchange(&overflow, false)) {
            ESP_LOGW(TAG, "GPIO queue overflow; discarding partial inputs");
            xQueueReset(edges);
            sample = read_inputs();
            input_filter_init(&filter, sample.ab, sample.ok, sample.cancel, sample.at_us);
            continue;
        }
#if CONFIG_MACHINE_GPIO_INPUT_DIAGNOSTICS
        if (sample.ab != filter.encoder) {
            ++encoder_edges;
            if ((sample.ab ^ filter.encoder) == 3) ++invalid_edges;
        }
#endif
        input_filter_result_t result = input_filter_sample(
            &filter, sample.ab, sample.ok, sample.cancel, sample.at_us,
            CONFIG_MACHINE_ENCODER_IDLE_MS * 1000LL, CONFIG_MACHINE_BUTTON_DEBOUNCE_MS * 1000LL);
        if (result.encoder) post(queue, INPUT_ENCODER, result.encoder);
        if (result.ok) post(queue, INPUT_OK, 0);
        if (result.cancel) post(queue, INPUT_CANCEL, 0);
#if CONFIG_MACHINE_GPIO_INPUT_DIAGNOSTICS
        if (encoder_edges && sample.at_us - last_report >= 100000) {
            ESP_LOGI(TAG, "Encoder GPIO CLK=%u DT=%u edges=%" PRIu32
                     " invalid=%" PRIu32 " partial=%d blocked=%d",
                     (unsigned)(sample.ab >> 1), (unsigned)(sample.ab & 1),
                     encoder_edges, invalid_edges, filter.steps, filter.emitted);
            encoder_edges = 0;
            invalid_edges = 0;
            last_report = sample.at_us;
        }
#endif
    }
}

esp_err_t input_driver_start(QueueHandle_t queue)
{
    ESP_RETURN_ON_FALSE(queue, ESP_ERR_INVALID_ARG, TAG, "Missing user input queue");
    ESP_RETURN_ON_FALSE(edges == NULL, ESP_ERR_INVALID_STATE, TAG, "Input already started");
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

    initial_sample = read_inputs();
    const int pins[] = {ENCODER_A_GPIO, ENCODER_B_GPIO, BUTTON_OK_GPIO, BUTTON_CANCEL_GPIO};
    size_t installed = 0;
    while (installed < sizeof(pins) / sizeof(pins[0])) {
        err = gpio_isr_handler_add(pins[installed], input_edge, NULL);
        if (err != ESP_OK) break;
        ++installed;
    }
    if (err == ESP_OK) {
        if (xTaskCreatePinnedToCore(input_task, "gpio_input", GPIO_INPUT_STACK, queue,
                                    GPIO_INPUT_PRIORITY, NULL, GPIO_INPUT_CORE) == pdPASS) {
            ESP_LOGI(TAG, "CLK=13 DT=14 OK=15 CANCEL=16; burst idle=%d ms, debounce=%d ms",
                     CONFIG_MACHINE_ENCODER_IDLE_MS, CONFIG_MACHINE_BUTTON_DEBOUNCE_MS);
            return ESP_OK;
        }
        err = ESP_ERR_NO_MEM;
    }
    while (installed) ESP_ERROR_CHECK(gpio_isr_handler_remove(pins[--installed]));
    vQueueDelete(edges);
    edges = NULL;
    return err;
}
