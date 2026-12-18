/* Load cell through the HX711: sampling, timeouts, tare and scaling. */

#include "load_cell.h"

#include "freertos/task.h"

#include "esp_attr.h"
#include "esp_check.h"
#include "esp_log.h"
#include "esp_rom_sys.h"
#include "soc/gpio_reg.h"
#include "soc/soc.h"

static const char *TAG = "load_cell";

static portMUX_TYPE clock_lock = portMUX_INITIALIZER_UNLOCKED;
static int32_t offset;                               /* raw reading at zero */
static float counts_per_gram = LOAD_CELL_COUNTS_PER_GRAM;

esp_err_t hx711_init(void)
{
    const gpio_config_t sck = {
        .pin_bit_mask = 1ULL << LOAD_CELL_SCK_GPIO,
        .mode = GPIO_MODE_OUTPUT,
    };
    const gpio_config_t dt = {
        .pin_bit_mask = 1ULL << LOAD_CELL_DT_GPIO,
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_ENABLE,
    };
    ESP_RETURN_ON_ERROR(gpio_set_level(LOAD_CELL_SCK_GPIO, 0), TAG, "SCK low");
    ESP_RETURN_ON_ERROR(gpio_config(&sck), TAG, "configure SCK");
    ESP_RETURN_ON_ERROR(gpio_config(&dt), TAG, "configure DT");
    return ESP_OK;
}

bool hx711_ready(void)
{
    return gpio_get_level(LOAD_CELL_DT_GPIO) == 0;
}

int32_t IRAM_ATTR hx711_read(void)
{
    uint32_t value = 0;

    /* SCK high for over 60 us powers down the HX711. */
    portENTER_CRITICAL(&clock_lock);
    for (int pulse = 0; pulse < 25; pulse++) {
        REG_WRITE(GPIO_OUT_W1TS_REG, 1U << LOAD_CELL_SCK_GPIO);
        esp_rom_delay_us(1);
        /* The 25th pulse selects channel A, gain 128, without a data bit. */
        if (pulse < 24) {
            value = (value << 1) | ((REG_READ(GPIO_IN_REG) >> LOAD_CELL_DT_GPIO) & 1U);
        }
        REG_WRITE(GPIO_OUT_W1TC_REG, 1U << LOAD_CELL_SCK_GPIO);
        esp_rom_delay_us(1);
    }
    portEXIT_CRITICAL(&clock_lock);

    /* Sign-extend the 24-bit two's complement sample. */
    return (int32_t)(value << 8) >> 8;
}

esp_err_t load_cell_init(void)
{
    ESP_RETURN_ON_ERROR(hx711_init(), TAG, "HX711 init");

    int32_t raw;
    ESP_RETURN_ON_ERROR(load_cell_read_raw(&raw, LOAD_CELL_SAMPLE_TIMEOUT), TAG,
                        "no sample on GPIO%d: HX711 not connected?", LOAD_CELL_DT_GPIO);
    ESP_LOGI(TAG, "SCK GPIO%d, DT GPIO%d, raw %ld", LOAD_CELL_SCK_GPIO,
             LOAD_CELL_DT_GPIO, (long)raw);
    return ESP_OK;
}

esp_err_t load_cell_read_raw(int32_t *raw, TickType_t timeout)
{
    const TickType_t start = xTaskGetTickCount();

    /* A sample comes every 100 ms: poll once per tick instead of busy-waiting. */
    while (!hx711_ready()) {
        if (xTaskGetTickCount() - start >= timeout) {
            return ESP_ERR_TIMEOUT;
        }
        vTaskDelay(1);
    }
    *raw = hx711_read();
    return ESP_OK;
}

/* Mean of samples raw readings. */
static esp_err_t read_average(int samples, int32_t *mean)
{
    ESP_RETURN_ON_FALSE(samples > 0, ESP_ERR_INVALID_ARG, TAG, "samples %d", samples);

    int64_t sum = 0;
    for (int i = 0; i < samples; i++) {
        int32_t raw;
        ESP_RETURN_ON_ERROR(load_cell_read_raw(&raw, LOAD_CELL_SAMPLE_TIMEOUT), TAG, "read");
        sum += raw;
    }
    *mean = (int32_t)(sum / samples);
    return ESP_OK;
}

esp_err_t load_cell_tare(int samples)
{
    ESP_RETURN_ON_ERROR(read_average(samples, &offset), TAG, "tare");
    ESP_LOGI(TAG, "tare: offset %ld", (long)offset);
    return ESP_OK;
}

float load_cell_raw_to_grams(int32_t raw)
{
    return (float)(raw - offset) / counts_per_gram;
}

esp_err_t load_cell_read_grams(float *grams)
{
    int32_t raw;
    ESP_RETURN_ON_ERROR(load_cell_read_raw(&raw, LOAD_CELL_SAMPLE_TIMEOUT), TAG, "read");
    *grams = load_cell_raw_to_grams(raw);
    return ESP_OK;
}

esp_err_t load_cell_calibrate(float known_grams, int samples)
{
    ESP_RETURN_ON_FALSE(known_grams > 0.0f, ESP_ERR_INVALID_ARG, TAG,
                        "known weight %.1f g", known_grams);

    int32_t mean;
    ESP_RETURN_ON_ERROR(read_average(samples, &mean), TAG, "calibrate");
    ESP_RETURN_ON_FALSE(mean != offset, ESP_ERR_INVALID_STATE, TAG,
                        "no change from the tare: is the weight on the cell?");

    counts_per_gram = (float)(mean - offset) / known_grams;
    ESP_LOGI(TAG, "calibrate: %.2f counts/g (set LOAD_CELL_COUNTS_PER_GRAM)",
             counts_per_gram);
    return ESP_OK;
}
