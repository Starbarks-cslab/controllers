#include "display_internal.h"
#include "input_pins.h"

#include "driver/gpio.h"
#include "esp_attr.h"
#include "esp_check.h"
#include "esp_lcd_io_spi.h"
#include "esp_lcd_panel_commands.h"
#include "esp_lcd_panel_io.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"

static const char *TAG = "ili9488";
static esp_lcd_panel_io_handle_t io;
static DMA_ATTR uint8_t wire[LCD_PIXELS * 3];

static esp_err_t validate_pins(void)
{
    const int pins[] = {
        CONFIG_MACHINE_LCD_SCLK, CONFIG_MACHINE_LCD_MOSI, CONFIG_MACHINE_LCD_CS,
        CONFIG_MACHINE_LCD_DC, CONFIG_MACHINE_LCD_RST, CONFIG_MACHINE_LCD_BL,
    };
    uint64_t used = INPUT_GPIO_MASK | (1ULL << GPIO_NUM_4); // Inputs and maintenance.
    for (size_t i = 0; i < sizeof(pins) / sizeof(pins[0]); ++i) {
        int pin = pins[i];
        // Exclude S3 straps, USB, flash/octal PSRAM, default UART and duplicates.
        if (!GPIO_IS_VALID_OUTPUT_GPIO(pin) || pin == 0 || pin == 3 ||
            pin == 19 || pin == 20 || (pin >= 26 && pin <= 37) ||
            (pin >= 43 && pin <= 46) || (used & (1ULL << pin))) {
            ESP_LOGE(TAG, "Reserved or duplicate LCD GPIO %d", pin);
            return ESP_ERR_INVALID_ARG;
        }
        used |= 1ULL << pin;
    }
    return ESP_OK;
}

esp_err_t ili9488_init(void)
{
    ESP_RETURN_ON_ERROR(validate_pins(), TAG, "Check wiring");
    const gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << CONFIG_MACHINE_LCD_RST) | (1ULL << CONFIG_MACHINE_LCD_BL),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&outputs), TAG, "GPIO");
    ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_MACHINE_LCD_BL, 0), TAG, "Backlight");
    ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_MACHINE_LCD_RST, 0), TAG, "Reset");
    vTaskDelay(pdMS_TO_TICKS(20) + 1);
    ESP_RETURN_ON_ERROR(gpio_set_level(CONFIG_MACHINE_LCD_RST, 1), TAG, "Reset");
    vTaskDelay(pdMS_TO_TICKS(120) + 1);

    const spi_bus_config_t bus = {
        .sclk_io_num = CONFIG_MACHINE_LCD_SCLK,
        .mosi_io_num = CONFIG_MACHINE_LCD_MOSI,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = sizeof(wire),
    };
    ESP_RETURN_ON_ERROR(spi_bus_initialize(SPI2_HOST, &bus, SPI_DMA_CH_AUTO), TAG, "SPI2");
    const esp_lcd_panel_io_spi_config_t config = {
        .cs_gpio_num = CONFIG_MACHINE_LCD_CS,
        .dc_gpio_num = CONFIG_MACHINE_LCD_DC,
        .pclk_hz = CONFIG_MACHINE_LCD_CLOCK_MHZ * 1000000,
        .trans_queue_depth = 1,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
    };
    esp_err_t err = esp_lcd_new_panel_io_spi(SPI2_HOST, &config, &io);
    if (err != ESP_OK) {
        spi_bus_free(SPI2_HOST);
        return err;
    }

    const uint8_t landscape_bgr = 0x28; // MV + BGR
    const uint8_t rgb666 = 0x66;
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_SLPOUT, NULL, 0), TAG, "Wake");
    vTaskDelay(pdMS_TO_TICKS(120) + 1);
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_MADCTL, &landscape_bgr, 1), TAG, "Rotation");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_COLMOD, &rgb666, 1), TAG, "Format");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_DISPON, NULL, 0), TAG, "Display on");
    return gpio_set_level(CONFIG_MACHINE_LCD_BL, 1);
}

esp_err_t ili9488_draw(const lv_area_t *area, const uint16_t *pixels)
{
    const uint8_t columns[] = { area->x1 >> 8, area->x1, area->x2 >> 8, area->x2 };
    const uint8_t rows[] = { area->y1 >> 8, area->y1, area->y2 >> 8, area->y2 };
    // IDF drains the preceding color DMA before sending CASET. Only then
    // may we overwrite wire; the LVGL source is never referenced by DMA.
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_CASET, columns, 4), TAG, "Column");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_tx_param(io, LCD_CMD_RASET, rows, 4), TAG, "Row");
    size_t count = lv_area_get_size(area);
    for (size_t i = 0; i < count; ++i) {
        uint16_t color = pixels[i];
        wire[3*i]     = ((color >> 8) & 0xf8) | ((color >> 13) & 4);
        wire[3*i + 1] = (color >> 3) & 0xfc;
        wire[3*i + 2] = ((color << 3) & 0xf8) | ((color >> 2) & 4);
    }
    return esp_lcd_panel_io_tx_color(io, LCD_CMD_RAMWR, wire, count * 3);
}
