#include "display.h"

#include "driver/spi_master.h"
#include "esp_lcd_ili9488.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_lvgl_port.h"
#include "lvgl.h"

#define LCD_HOST SPI2_HOST
#define LCD_WIDTH 320
#define LCD_HEIGHT 480
#define LCD_BUFFER_PIXELS (LCD_WIDTH * 20)

static lv_obj_t *state_label;
static lv_obj_t *phase_label;
static lv_obj_t *detail_label;
static lv_obj_t *selection_label;

esp_err_t display_init(void)
{
    esp_err_t err;
    esp_lcd_panel_io_handle_t io = NULL;
    esp_lcd_panel_handle_t panel = NULL;
    bool lvgl_started = false;
    const spi_bus_config_t bus = {
        .sclk_io_num = 12,
        .mosi_io_num = 11,
        .miso_io_num = -1,
        .quadwp_io_num = -1,
        .quadhd_io_num = -1,
        .max_transfer_sz = LCD_BUFFER_PIXELS * 3,
    };
    err = spi_bus_initialize(LCD_HOST, &bus, SPI_DMA_CH_AUTO);
    if (err != ESP_OK) return err;

    const esp_lcd_panel_io_spi_config_t io_config = {
        .dc_gpio_num = 9,
        .cs_gpio_num = 10,
        .pclk_hz = 4 * 1000 * 1000,
        .lcd_cmd_bits = 8,
        .lcd_param_bits = 8,
        .spi_mode = 0,
        .trans_queue_depth = 1,
    };
    err = esp_lcd_new_panel_io_spi(LCD_HOST, &io_config, &io);
    if (err != ESP_OK) goto fail;

    const esp_lcd_panel_dev_config_t panel_config = {
        .reset_gpio_num = 8,
        .rgb_ele_order = LCD_RGB_ELEMENT_ORDER_BGR,
        .bits_per_pixel = 18,
    };
    err = esp_lcd_new_panel_ili9488(io, &panel_config, LCD_BUFFER_PIXELS, &panel);
    if (err != ESP_OK) goto fail;
    err = esp_lcd_panel_reset(panel);
    if (err != ESP_OK) goto fail;
    err = esp_lcd_panel_init(panel);
    if (err != ESP_OK) goto fail;

    const lvgl_port_cfg_t lvgl_config = ESP_LVGL_PORT_INIT_CONFIG();
    err = lvgl_port_init(&lvgl_config);
    if (err != ESP_OK) goto fail;
    lvgl_started = true;
    const lvgl_port_display_cfg_t display_config = {
        .io_handle = io,
        .panel_handle = panel,
        .buffer_size = LCD_BUFFER_PIXELS,
        .double_buffer = false,
        .hres = LCD_WIDTH,
        .vres = LCD_HEIGHT,
        .color_format = LV_COLOR_FORMAT_RGB565,
        .flags = { .buff_dma = true },
    };
    lv_display_t *display = lvgl_port_add_disp(&display_config);
    if (display == NULL) {
        err = ESP_ERR_NO_MEM;
        goto fail;
    }

    if (!lvgl_port_lock(0)) {
        ESP_ERROR_CHECK_WITHOUT_ABORT(lvgl_port_remove_disp(display));
        err = ESP_FAIL;
        goto fail;
    }
    lv_obj_t *screen = lv_display_get_screen_active(display);
    state_label = lv_label_create(screen);
    phase_label = lv_label_create(screen);
    detail_label = lv_label_create(screen);
    selection_label = lv_label_create(screen);
    lv_obj_align(state_label, LV_ALIGN_TOP_LEFT, 16, 24);
    lv_obj_align(phase_label, LV_ALIGN_TOP_LEFT, 16, 56);
    lv_obj_set_width(detail_label, LCD_WIDTH - 32);
    lv_label_set_long_mode(detail_label, LV_LABEL_LONG_WRAP);
    lv_obj_align(detail_label, LV_ALIGN_TOP_LEFT, 16, 88);
    lv_obj_set_width(selection_label, LCD_WIDTH - 32);
    lv_label_set_long_mode(selection_label, LV_LABEL_LONG_WRAP);
    lv_obj_align(selection_label, LV_ALIGN_TOP_LEFT, 16, 176);
    lvgl_port_unlock();
    return ESP_OK;

fail:
    if (lvgl_started) ESP_ERROR_CHECK_WITHOUT_ABORT(lvgl_port_deinit());
    if (panel) ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_panel_del(panel));
    if (io) ESP_ERROR_CHECK_WITHOUT_ABORT(esp_lcd_panel_io_del(io));
    ESP_ERROR_CHECK_WITHOUT_ABORT(spi_bus_free(LCD_HOST));
    return err;
}

void display_update(const machine_state_snapshot_t *machine, const char *selection)
{
    if (!lvgl_port_lock(0)) {
        ESP_LOGE("display", "Could not lock display");
        return;
    }
    lv_label_set_text_fmt(state_label, "State: %s", machine_state_name(machine->state));
    lv_label_set_text_fmt(phase_label, "Phase: %s", machine_phase_name(machine->phase));
    lv_label_set_text(detail_label, machine->reason[0] ? machine->reason : machine->message);
    lv_label_set_text(selection_label, selection);
    lvgl_port_unlock();
}
