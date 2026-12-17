#pragma once

#include <stdint.h>

#include "esp_err.h"
#include "lvgl.h"

#define LCD_WIDTH 480
#define LCD_HEIGHT 320
#define LCD_ROWS 4
#define LCD_PIXELS (LCD_WIDTH * LCD_ROWS)

esp_err_t ili9488_init(void);
esp_err_t ili9488_draw(const lv_area_t *area, const uint16_t *pixels);

esp_err_t external_display_init(void);
void external_display_draw(const lv_area_t *area, const uint16_t *pixels);
void external_display_refresh(lv_display_t *display);
