/* Load cell through the HX711: timeouts, tare and scaling over hx711.S. */

#include "load_cell.h"

#include "freertos/task.h"

#include "esp_check.h"
#include "esp_log.h"
#include "soc/gpio_reg.h"
#include "soc/gpio_sig_map.h"
#include "soc/io_mux_reg.h"

static const char *TAG = "load_cell";

/* The assembly hard-codes these values: keep them in step. */
_Static_assert(DR_REG_GPIO_BASE == 0x60004000, "GPIO_BASE in hx711.S");
_Static_assert(GPIO_OUT_W1TS_REG == DR_REG_GPIO_BASE + 0x08, "GPIO_OUT_W1TS in hx711.S");
_Static_assert(GPIO_OUT_W1TC_REG == DR_REG_GPIO_BASE + 0x0C, "GPIO_OUT_W1TC in hx711.S");
_Static_assert(GPIO_ENABLE_W1TS_REG == DR_REG_GPIO_BASE + 0x24, "GPIO_ENABLE_W1TS in hx711.S");
_Static_assert(GPIO_ENABLE_W1TC_REG == DR_REG_GPIO_BASE + 0x28, "GPIO_ENABLE_W1TC in hx711.S");
_Static_assert(GPIO_IN_REG == DR_REG_GPIO_BASE + 0x3C, "GPIO_IN in hx711.S");
#ifdef MODULE_PICO2
_Static_assert(GPIO_FUNC9_OUT_SEL_CFG_REG == DR_REG_GPIO_BASE + 0x554 + 4 * LOAD_CELL_SCK_GPIO,
               "GPIO_FUNC0_OUT_SEL in hx711.S");
_Static_assert(IO_MUX_GPIO9_REG == DR_REG_IO_MUX_BASE + 0x04 + 4 * LOAD_CELL_SCK_GPIO, "SCK IO MUX");
_Static_assert(IO_MUX_GPIO10_REG == DR_REG_IO_MUX_BASE + 0x04 + 4 * LOAD_CELL_DT_GPIO, "DT IO MUX");
#else
_Static_assert(GPIO_FUNC5_OUT_SEL_CFG_REG == DR_REG_GPIO_BASE + 0x554 + 4 * LOAD_CELL_SCK_GPIO,
               "GPIO_FUNC0_OUT_SEL in hx711.S");
_Static_assert(SIG_GPIO_OUT_IDX == 128, "SIG_GPIO_OUT_IDX in hx711.S");
_Static_assert(DR_REG_IO_MUX_BASE == 0x60009000, "IO_MUX_BASE in hx711.S");
_Static_assert(IO_MUX_GPIO5_REG == DR_REG_IO_MUX_BASE + 0x04 + 4 * LOAD_CELL_SCK_GPIO, "SCK IO MUX");
_Static_assert(IO_MUX_GPIO6_REG == DR_REG_IO_MUX_BASE + 0x04 + 4 * LOAD_CELL_DT_GPIO, "DT IO MUX");
#endif
_Static_assert(FUN_PU == (1 << 8) && FUN_IE == (1 << 9), "FUN_PU/FUN_IE in hx711.S");
_Static_assert(FUN_DRV_S == 10 && MCU_SEL_S == 12 && PIN_FUNC_GPIO == 1,
               "FUN_DRV/MCU_SEL in hx711.S");

static int32_t offset;                               /* raw reading at zero */
static float counts_per_gram = LOAD_CELL_COUNTS_PER_GRAM;

esp_err_t load_cell_init(void)
{
    hx711_init();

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
