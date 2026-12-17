#include "machine_display.h"
#include "display_internal.h"

#include <inttypes.h>
#include <stdio.h>
#include <string.h>
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "sdkconfig.h"
#include "ble/ble.h"
#include "state/machine_identity.h"
#include "state/machine_state.h"
#include "state/selection_state.h"
#include "state/user_auth.h"

static const char *TAG = "display";
_Static_assert(LV_DRAW_BUF_STRIDE_ALIGN <= 2, "RGB565 requires packed LVGL rows");
static uint16_t draw_buffer[LCD_PIXELS] __attribute__((aligned(LV_DRAW_BUF_ALIGN)));
enum {
    GREEN = 0x073e2d, CREAM = 0xf7f1de, MUTED = 0x506b60, RED = 0xc63731,
    DIVIDER = 0xbdceba, MINT = 0xedf0e3, DONE = 0x218b52
};
enum {
    SPLASH, LOGO, BADGE, LOADING, FAULT, CHOOSE, GOLD, BLUE, EMPTY,
    SIDE_GOLD, SIDE_BLUE, SIDE_EMPTY, SERVICE, SIGN_IN, ART_COUNT
};
static lv_image_dsc_t art[ART_COUNT];

static esp_err_t load_art(void)
{
    extern const uint8_t start[] asm("_binary_starbarks_rgb565_start");
    extern const uint8_t end[] asm("_binary_starbarks_rgb565_end");
    const uint8_t *p = start;
    for (int i = 0; i < ART_COUNT; i++) {
        if (end - p < 4) return ESP_ERR_INVALID_SIZE;
        unsigned w = p[0] | p[1] << 8, h = p[2] | p[3] << 8;
        p += 4;
        if (!w || !h || w > LCD_WIDTH || h > LCD_HEIGHT || end - p < w * h * 2)
            return ESP_ERR_INVALID_SIZE;
        art[i] = (lv_image_dsc_t){
            .header = {.magic = LV_IMAGE_HEADER_MAGIC, .cf = LV_COLOR_FORMAT_RGB565,
                       .w = w, .h = h, .stride = w * 2},
            .data_size = w * h * 2, .data = p,
        };
        p += art[i].data_size;
    }
    return p == end ? ESP_OK : ESP_ERR_INVALID_SIZE;
}

static uint32_t ticks_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *data)
{
    const uint16_t *pixels = (const uint16_t *)data;
#if CONFIG_MACHINE_DISPLAY_EXTERNAL
    external_display_draw(area, pixels);
#endif
#if CONFIG_MACHINE_DISPLAY_PANEL
    ESP_ERROR_CHECK_WITHOUT_ABORT(ili9488_draw(area, pixels));
#endif
    lv_display_flush_ready(display);
}

static void picture(int id, int x, int y)
{
    lv_obj_t *image = lv_image_create(lv_screen_active());
    lv_image_set_src(image, &art[id]);
    lv_obj_set_pos(image, x, y);
}

static void box(int x, int y, int w, int h, int radius, uint32_t color)
{
    lv_obj_t *obj = lv_obj_create(lv_screen_active());
    lv_obj_remove_style_all(obj);
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, w, h);
    lv_obj_set_style_radius(obj, radius, 0);
    lv_obj_set_style_bg_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(obj, LV_OPA_COVER, 0);
}

static lv_obj_t *label(int x, int y, int width, uint32_t color, lv_text_align_t align, const char *value)
{
    lv_obj_t *obj = lv_label_create(lv_screen_active());
    lv_obj_set_pos(obj, x, y);
    lv_obj_set_size(obj, width, 18);
    lv_obj_set_style_text_color(obj, lv_color_hex(color), 0);
    lv_obj_set_style_text_align(obj, align, 0);
    lv_label_set_long_mode(obj, LV_LABEL_LONG_MODE_DOTS);
    lv_label_set_text(obj, value);
    return obj;
}

static void heading(int x, int y, const char *value)
{
    lv_obj_t *obj = label(x, y, 458 - x, GREEN, LV_TEXT_ALIGN_LEFT, value);
    lv_obj_set_height(obj, 32);
    lv_obj_set_style_text_font(obj, &lv_font_montserrat_24, 0);
}

static void header(const char *status)
{
    box(0, 0, 480, 52, 0, GREEN);
    picture(LOGO, 22, 6);
    if (!status) return;
    box(310, 13, 148, 26, 13, 0x245741);
    label(310, 17, 148, CREAM, LV_TEXT_ALIGN_CENTER, status);
}

static void footer(const char *left, const char *right)
{
    box(0, 266, 480, 1, 0, DIVIDER);
    label(22, 285, 300, MUTED, LV_TEXT_ALIGN_LEFT, left);
    label(322, 285, 136, MUTED, LV_TEXT_ALIGN_RIGHT, right);
}

static void bay(int index, int center, bool available, bool selected)
{
    char name[24];
    if (index < 26) snprintf(name, sizeof(name), "Bay %c", 'A' + index);
    else snprintf(name, sizeof(name), "Bay %d", index + 1);
    int variant = available ? index % 2 : 2;
    picture((selected ? GOLD : SIDE_GOLD) + variant, center - (selected ? 56 : 42), 100);
    label(center - 42, 220, 84, selected ? GREEN : MUTED, LV_TEXT_ALIGN_CENTER, name);
}

typedef struct {
    machine_state_t state;
    int64_t budget;
    int index, count;
    bool signed_in, pending, success, error, available, prev, next;
    char flavor[64], message[MACHINE_STATE_REASON_SIZE], weight[24];
} screen_t;

static void selection(const screen_t *s)
{
    header(NULL);
    char budget[32];
    snprintf(budget, sizeof(budget), "%" PRId64, s->budget);
    label(88, 17, 286, CREAM, LV_TEXT_ALIGN_RIGHT, "BUDGET LEFT");
    box(382, 13, 76, 26, 5, CREAM);
    label(382, 17, 76, GREEN, LV_TEXT_ALIGN_CENTER, budget);
    picture(CHOOSE, 160, 60);
    if (s->count > 2 || (s->count == 2 && s->index == 1))
        bay((s->index + s->count - 1) % s->count, 142, s->prev, false);
    if (s->count > 2 || (s->count == 2 && s->index == 0))
        bay((s->index + 1) % s->count, 338, s->next, false);
    if (s->count) bay(s->index, 240, s->available, true);
    label(14, 243, 452, MUTED, LV_TEXT_ALIGN_CENTER, s->available && s->budget > 0 ?
          "Turn to select   /   OK to dispense   /   Cancel to exit" : "Turn to select   /   Cancel to exit");
    box(0, 266, 480, 54, 0, MINT);
    box(0, 266, 480, 1, 0, DIVIDER);
    label(22, 273, 196, MUTED, LV_TEXT_ALIGN_LEFT, "FLAVOR");
    label(22, 293, 196, GREEN, LV_TEXT_ALIGN_LEFT, s->flavor);
    label(226, 273, 130, MUTED, LV_TEXT_ALIGN_LEFT, "STATUS");
    label(226, 293, 130, GREEN, LV_TEXT_ALIGN_LEFT, s->available ? "Available" : "Unavailable");
    label(362, 273, 96, MUTED, LV_TEXT_ALIGN_LEFT, "WEIGHT");
    label(362, 293, 96, GREEN, LV_TEXT_ALIGN_LEFT, s->weight);
}

static void progress(const screen_t *s)
{
    header(s->error ? "STOPPED" : s->success ? "COMPLETE" : "DISPENSING");
    heading(22, 60, s->error ? "Dispense stopped" : s->success ? "Capsule ready" : "Preparing your capsule");
    const char *steps[] = {"Checking Balance", "Dispensing Capsule", "Validating"};
    int active = s->success ? 3 : s->budget <= 0 ? 0 : 1;
    for (int i = 0; i < 3; i++) {
        int y = 92 + 48 * i;
        bool failed = s->error && i == active;
        label(22, y, 240, GREEN, LV_TEXT_ALIGN_LEFT, steps[i]);
        label(265, y, 193, failed ? RED : MUTED, LV_TEXT_ALIGN_RIGHT,
              i < active ? "COMPLETE" : failed ? "FAILED" : i == active ? "IN PROGRESS" :
              s->error ? "NOT STARTED" : "WAITING");
        box(22, y + 24, 436, 8, 4, failed ? RED : i <= active ? DONE : 0xd8e0cf);
    }
    label(22, 234, 436, s->error ? RED : MUTED, LV_TEXT_ALIGN_LEFT,
          s->pending ? "Please wait while your capsule is dispensed." : s->message);
    footer(s->flavor, s->pending ? "Please wait" : "Turn or cancel");
}

static void render(const screen_t *s)
{
    lv_obj_t *screen = lv_screen_active();
    lv_obj_clean(screen);
    lv_obj_set_style_bg_color(screen, lv_color_hex(s->state == MACHINE_BOOTING ? GREEN : CREAM), 0);
    if (s->state == MACHINE_BOOTING) {
        picture(SPLASH, 128, 44);
    } else if (s->state == MACHINE_OUT_OF_SERVICE) {
        header("SYSTEM ERROR");
        picture(FAULT, 20, 120);
        label(114, 132, 344, MUTED, LV_TEXT_ALIGN_LEFT, "SYSTEM FAULT");
        heading(114, 153, "Dispenser offline");
        footer(s->message, "");
    } else if (s->state == MACHINE_MAINTENANCE) {
        header("SERVICE MODE");
        picture(SERVICE, 20, 72);
        box(22, 140, 436, 36, 12, MINT);
        label(34, 149, 200, GREEN, LV_TEXT_ALIGN_LEFT, "Dispenser");
        label(246, 149, 200, MUTED, LV_TEXT_ALIGN_RIGHT, "PAUSED");
    } else if (!s->signed_in && !s->error && s->message[0]) {
        header("LOADING");
        picture(LOADING, 20, 120);
        label(114, 132, 344, MUTED, LV_TEXT_ALIGN_LEFT, "PREPARING SELECTION");
        heading(114, 153, "Loading");
        footer(s->message, "Please wait");
    } else if (!s->signed_in) {
        header(NULL);
        picture(SIGN_IN, 380, 12);
        picture(BADGE, 20, 96);
        footer(s->error ? s->message : "Badge reader ready", "Starbarks");
    } else if (s->pending || s->success || s->error) {
        progress(s);
    } else {
        selection(s);
    }
}

static void update(void)
{
    static screen_t previous;
    static bool drawn;
    machine_state_snapshot_t machine = machine_state_get();
    selection_state_snapshot_t item = selection_state_get();
    user_auth_snapshot_t auth = user_auth_get();
    screen_t s;
    memset(&s, 0, sizeof(s));
    s.state = machine.state;
    s.signed_in = auth.card_identifier[0] != '\0';
    s.budget = auth.remaining_capsules;
    s.pending = item.pending;
    s.error = item.error;
    s.success = item.success;
    strlcpy(s.message, machine.state == MACHINE_OUT_OF_SERVICE ? machine.reason : item.message, sizeof(s.message));
    if (item.has_selection) {
        s.index = item.selected_index;
        s.count = item.module_count;
        s.available = item.available;
        strlcpy(s.flavor, item.flavor_id, sizeof(s.flavor));
        if (s.available) snprintf(s.weight, sizeof(s.weight), "%.1f g", item.weight_grams);
        else strlcpy(s.weight, "-", sizeof(s.weight));
        if (s.count > 1) {
            const machine_snapshot_t *config = machine_identity_acquire();
            if (config && config->module_count == item.module_count) {
                double weight;
                int prev = (s.index + s.count - 1) % s.count;
                int next = (s.index + 1) % s.count;
                s.prev = ble_module_available(config->modules[prev].module_id, &weight);
                s.next = ble_module_available(config->modules[next].module_id, &weight);
            }
            machine_identity_release();
        }
    }
    if (!drawn || memcmp(&s, &previous, sizeof(s))) {
        render(&s);
        previous = s;
        drawn = true;
    }
}

static void display_task(void *arg)
{
    lv_obj_remove_flag(lv_screen_active(), LV_OBJ_FLAG_SCROLLABLE);
    uint32_t previous = ticks_ms() - 100;
    for (;;) {
        uint32_t now = ticks_ms();
        if (now - previous >= 100) {
            update();
            previous = now;
        }
        lv_timer_handler();
#if CONFIG_MACHINE_DISPLAY_EXTERNAL
        external_display_refresh(arg);
#endif
        vTaskDelay(pdMS_TO_TICKS(10) + (pdMS_TO_TICKS(10) == 0));
    }
}

esp_err_t machine_display_init(void)
{
    ESP_RETURN_ON_ERROR(load_art(), TAG, "Invalid Starbarks artwork");
    ESP_LOGI(TAG, "Free internal heap before display: %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
#if CONFIG_MACHINE_DISPLAY_PANEL
    ESP_RETURN_ON_ERROR(ili9488_init(), TAG, "Panel setup");
#endif
    lv_init();
    lv_tick_set_cb(ticks_ms);
    lv_display_t *display = lv_display_create(LCD_WIDTH, LCD_HEIGHT);
    if (!display) return ESP_ERR_NO_MEM;
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, draw_buffer, NULL, sizeof(draw_buffer), LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(display, flush);
#if CONFIG_MACHINE_DISPLAY_EXTERNAL
    ESP_RETURN_ON_ERROR(external_display_init(), TAG, "External display setup");
#endif
    if (xTaskCreate(display_task, "lcd_ui", 8192, display, 2, NULL) != pdPASS) return ESP_ERR_NO_MEM;
    ESP_LOGI(TAG, "Free internal heap after display: %u", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL));
    return ESP_OK;
}
