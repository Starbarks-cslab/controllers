#include "display_ui.h"

#include <inttypes.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "esp_log.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "ble/ble.h"
#include "mqtt/mqtt.h"
#include "wifi/wifi.h"
#include "lvgl.h"
#include "ui/controller_ui.h"

typedef enum {
    SCREEN_BOOTING,
    SCREEN_ERROR,
    SCREEN_LOADING,
    SCREEN_SIGN_IN,
    SCREEN_SELECTION,
    SCREEN_DISPENSING,
    SCREEN_MAINTENANCE,
    SCREEN_ADMIN_MENU,
    SCREEN_REFILL,
    SCREEN_DIAGNOSIS,
} display_screen_t;

static lv_obj_t *screen;
static display_screen_t current_screen;

static lv_obj_t *screen_create(display_screen_t kind)
{
    switch (kind) {
    case SCREEN_BOOTING: return booting_create();
    case SCREEN_ERROR: return system_fault_create();
    case SCREEN_LOADING: return loading_create();
    case SCREEN_SIGN_IN: return sign_in_create();
    case SCREEN_SELECTION: return capsule_select_create();
    case SCREEN_DISPENSING: return dispensing_create();
    case SCREEN_MAINTENANCE: return maintenance_create();
    case SCREEN_ADMIN_MENU: return admin_menu_create();
    case SCREEN_REFILL: return refill_create();
    case SCREEN_DIAGNOSIS: return diagnosis_create();
    }
    return NULL;
}

static lv_obj_t *widget(const char *name)
{
    lv_obj_t *obj = lv_obj_find_by_name(screen, name);
    configASSERT(obj != NULL);
    return obj;
}

/* Setting a label or image redraws it even when nothing changed, and every
 * redrawn pixel crosses the SPI bus. Touch only what differs. */
static void set_text(lv_obj_t *label, const char *text)
{
    if (strcmp(lv_label_get_text(label), text) != 0) lv_label_set_text(label, text);
}

static void set_image(lv_obj_t *image, const void *src)
{
    if (lv_image_get_src(image) != src) lv_image_set_src(image, src);
}

/* A flavour keeps one colour wherever its card is drawn. The card assets are
 * yellow when selected and blue at the side, which read as two flavours
 * trading colours; a tint by position in the dispenser replaces that. */
static const uint32_t flavor_colors[] = {0xF2C14E, 0x62B6E8, 0x7BC47F, 0xE58FB1, 0xB79CED, 0xF28C57};

static void set_tint(lv_obj_t *image, const machine_snapshot_t *identity, const machine_module_t *module,
                     bool tinted)
{
    const size_t index = module ? (size_t)(module - identity->modules) : 0;
    const lv_color_t color = lv_color_hex(flavor_colors[index % (sizeof(flavor_colors) / sizeof(flavor_colors[0]))]);
    const lv_opa_t opa = tinted && module ? LV_OPA_90 : LV_OPA_TRANSP;
    if (lv_obj_get_style_image_recolor_opa(image, 0) == opa &&
        (opa == LV_OPA_TRANSP || lv_color_eq(lv_obj_get_style_image_recolor(image, 0), color))) return;
    lv_obj_set_style_image_recolor(image, color, 0);
    lv_obj_set_style_image_recolor_opa(image, opa, 0);
}

static void set_message(const char *name, const char *text)
{
    lv_obj_t *label = widget(name);
    set_text(label, text);
    lv_obj_set_hidden(label, !*text);
}

static display_screen_t screen_for(const machine_state_snapshot_t *machine,
                                   const user_auth_snapshot_t *auth)
{
    if (machine->state != MACHINE_BOOTING && auth->is_admin && auth->card_identifier[0]) {
        switch (machine->phase) {
        case MACHINE_PHASE_ADMIN_MENU: return SCREEN_ADMIN_MENU;
        case MACHINE_PHASE_REFILL: return SCREEN_REFILL;
        case MACHINE_PHASE_DIAGNOSIS: return SCREEN_DIAGNOSIS;
        default: break;
        }
    }
    switch (machine->state) {
    case MACHINE_BOOTING: return SCREEN_BOOTING;
    case MACHINE_OUT_OF_SERVICE: return SCREEN_ERROR;
    case MACHINE_MAINTENANCE: return SCREEN_MAINTENANCE;
    case MACHINE_IDLE:
    case MACHINE_WORKING:
        switch (machine->phase) {
        case MACHINE_PHASE_LOGIN: return SCREEN_SIGN_IN;
        case MACHINE_PHASE_LOADING: return SCREEN_LOADING;
        case MACHINE_PHASE_SELECTION: return SCREEN_SELECTION;
        case MACHINE_PHASE_DISPENSING: return SCREEN_DISPENSING;
        case MACHINE_PHASE_CHECKING_BUDGET: return SCREEN_DISPENSING;
        case MACHINE_PHASE_ADMIN_MENU:
        case MACHINE_PHASE_REFILL:
        case MACHINE_PHASE_DIAGNOSIS:
            break;
        }
    }
    ESP_LOGE("display", "Unknown machine state/phase: %d/%d", machine->state, machine->phase);
    return SCREEN_ERROR;
}

static const machine_module_t *selected_module(const machine_state_snapshot_t *machine,
                                               const machine_snapshot_t *identity)
{
    if (identity && machine->selected_index >= 0 &&
        (size_t)machine->selected_index < identity->module_count) {
        return &identity->modules[machine->selected_index];
    }
    return NULL;
}

static void update_neighbor(const machine_snapshot_t *identity, const machine_module_t *module, bool previous)
{
    lv_obj_t *card = widget(previous ? "previous_card" : "next_card");
    lv_obj_t *icon = widget(previous ? "previous_icon" : "next_icon");
    lv_obj_t *name = widget(previous ? "previous_name" : "next_name");
    lv_obj_set_hidden(card, module == NULL);
    lv_obj_set_hidden(icon, module == NULL);
    lv_obj_set_hidden(name, module == NULL);
    if (module == NULL) return;

    const bool unavailable = machine_module_unavailable_reason(module) != NULL;
    set_image(card, unavailable ? unavailable_card : available_card);
    set_tint(card, identity, module, !unavailable);
    /* The blue asset faces left; the checkerboard asset faces right. */
    lv_image_set_rotation(card, previous == unavailable ? 1800 : 0);
    set_image(icon, unavailable ? cross_icon : capsule_small_icon);
    lv_obj_set_size(icon, unavailable ? 26 : 35, unavailable ? 26 : 32);
    lv_obj_set_pos(icon, (previous ? 147 : 333) - (unavailable ? 13 : 17),
                   157 - (unavailable ? 13 : 16));
    set_text(name, module->flavor_name);
}

static void update_selection(const machine_state_snapshot_t *machine,
                             const user_auth_snapshot_t *auth, const machine_snapshot_t *identity)
{
    lv_obj_t *name = widget("user_name");
    set_text(name, auth->name);
    lv_point_t size;
    lv_text_get_size(&size, auth->name, name_font, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
    const int32_t width = LV_CLAMP(71, size.x + 43, 200);
    lv_obj_set_width(widget("user_pill"), width);
    lv_obj_set_x(widget("user_pill"), 321 - width);
    lv_obj_set_width(name, width - 43);
    char text[24];
    snprintf(text, sizeof(text), "%" PRId64, auth->remaining_capsules);
    set_text(widget("budget"), text);

    const machine_module_t *module = selected_module(machine, identity);
    const char *reason = module ? machine_module_unavailable_reason(module) :
                                 "Selection is no longer available";
    set_text(widget("selected"), module ? module->flavor_name : "No capsule");
    set_image(widget("selected_card"), reason ? unavailable_selected_card : selected_card_image);
    set_tint(widget("selected_card"), identity, module, !reason);
    set_image(widget("selected_icon"), reason ? cross_icon : capsule_icon);
    lv_obj_set_size(widget("selected_icon"), reason ? 26 : 44, reason ? 26 : 40);
    lv_obj_set_pos(widget("selected_icon"), reason ? 226 : 217, reason ? 142 : 135);
    set_message("message", machine->message[0] ? machine->message : reason ? reason : "");

    const machine_module_t *previous = NULL;
    const machine_module_t *next = NULL;
    if (module && identity->module_count == 2) {
        /* Two flavours keep their order: the other one stays on its own side
         * instead of always appearing on the left. */
        const size_t index = (size_t)machine->selected_index;
        if (index == 0) next = &identity->modules[1];
        else previous = &identity->modules[0];
    } else if (module && identity->module_count > 2) {
        const size_t index = (size_t)machine->selected_index;
        previous = &identity->modules[(index + identity->module_count - 1) % identity->module_count];
        next = &identity->modules[(index + 1) % identity->module_count];
    }
    update_neighbor(identity, previous, true);
    update_neighbor(identity, next, false);

    snprintf(text, sizeof(text), "\xE2\x80\x94");
    if (module && module->ble_confirmed && machine_module_stock(module) != MACHINE_STOCK_UNCERTAIN) {
        /* The server's estimate: whole capsules in the weight less the tolerance. */
        const double count = floor(fmax(0, module->weight_grams - module->sensor_tolerance) /
                                   module->unit_weight);
        if (isfinite(count) && count >= 0 && count < (double)INT64_MAX) {
            snprintf(text, sizeof(text), "~%" PRId64, (int64_t)count);
        } else {
            ESP_LOGW("display", "Stock estimate is out of range for module %s", module->module_id);
        }
    }
    set_text(widget("stock"), text);
}

static void update_dispensing(const machine_state_snapshot_t *machine, const machine_snapshot_t *identity)
{
    const bool checking = machine->phase == MACHINE_PHASE_CHECKING_BUDGET;
    lv_label_set_text(widget("balance_status"), checking ? "IN PROGRESS" : "COMPLETE");
    /* Bars indicate activity, not measured completion percentages. */
    lv_bar_set_value(widget("balance_progress"), 100, LV_ANIM_OFF);
    lv_label_set_text(widget("dispense_status"), checking ? "WAITING" : "IN PROGRESS");
    lv_obj_set_style_text_color(widget("dispense_status"),
                               lv_color_hex(checking ? 0x50675b : 0x238a53), 0);
    lv_bar_set_value(widget("dispense_progress"), checking ? 0 : 100, LV_ANIM_OFF);
    lv_label_set_text(widget("validation_status"), "WAITING");
    lv_bar_set_value(widget("validation_progress"), 0, LV_ANIM_OFF);
    set_message("message", checking ? "Please wait while we check your balance." :
                                     "Please wait while we dispense and validate your capsule.");
    const machine_module_t *module = selected_module(machine, identity);
    lv_label_set_text_fmt(widget("dispense_capsule"), "%s \xE2\x80\xA2 1 capsule",
                         module ? module->flavor_name : "Capsule");
}

static void rotate_loading_icon(void *obj, int32_t angle)
{
    lv_image_set_rotation(obj, angle);
}

static void start_loading_animation(void)
{
    lv_anim_t animation;
    lv_anim_init(&animation);
    lv_anim_set_var(&animation, widget("loading_icon"));
    lv_anim_set_exec_cb(&animation, rotate_loading_icon);
    lv_anim_set_values(&animation, 0, 3600);
    lv_anim_set_duration(&animation, 1600);
    lv_anim_set_repeat_count(&animation, LV_ANIM_REPEAT_INFINITE);
    lv_anim_start(&animation);
}

static void update_admin_menu(const machine_state_snapshot_t *machine, const user_auth_snapshot_t *auth)
{
    lv_label_set_text(widget("user_name"), auth->name);
    const char *options[MACHINE_ADMIN_OPTION_COUNT] = {
        "capsules_option", "refill_option", "diagnosis_option",
    };
    for (int i = 0; i < MACHINE_ADMIN_OPTION_COUNT; ++i) {
        lv_obj_t *option = widget(options[i]);
        const bool selected = machine->selected_index == i;
        lv_obj_set_style_bg_color(option, lv_color_hex(selected ? 0xd5e6cf : 0xf7f1de), 0);
        lv_obj_set_style_border_color(option, lv_color_hex(selected ? 0xddbe65 : 0xbdceba), 0);
        lv_obj_set_style_border_width(option, selected ? 2 : 1, 0);
    }
    set_message("message", machine->message[0] ? machine->message : machine->reason);
}

static void update_diagnosis(const machine_state_snapshot_t *machine, const machine_snapshot_t *identity)
{
    lv_label_set_text_fmt(widget("state"), "%s / app %s",
                         machine->reason[0] ? machine->reason : machine_state_name(machine->state),
                         esp_app_get_description()->version);
    lv_label_set_text(widget("wifi"), "Disconnected");
    lv_label_set_text(widget("ip"), "\xE2\x80\x94");
    if (wifi_is_connected()) {
        wifi_ap_record_t ap;
        esp_err_t err = esp_wifi_sta_get_ap_info(&ap);
        if (err == ESP_OK) {
            lv_label_set_text_fmt(widget("wifi"), "Connected / %d dBm", ap.rssi);
        } else {
            lv_label_set_text(widget("wifi"), "Signal unavailable");
            if (err != ESP_ERR_WIFI_NOT_CONNECT) {
                ESP_LOGW("display", "Cannot read Wi-Fi signal: %s", esp_err_to_name(err));
            }
        }
        esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
        esp_netif_ip_info_t ip;
        if (!netif) {
            ESP_LOGW("display", "Station network interface unavailable");
        } else {
            err = esp_netif_get_ip_info(netif, &ip);
            if (err != ESP_OK) {
                ESP_LOGW("display", "Cannot read IP address: %s", esp_err_to_name(err));
            } else if (ip.ip.addr) {
                lv_label_set_text_fmt(widget("ip"), IPSTR, IP2STR(&ip.ip));
            }
        }
    }
    lv_label_set_text(widget("mqtt"), mqtt_is_connected() ? "Connected" : "Disconnected");
    lv_label_set_text(widget("ble"), ble_is_ready() ? "Ready" : "Not ready");
    const int64_t seconds = esp_timer_get_time() / 1000000;
    lv_label_set_text_fmt(widget("uptime"), "%" PRId64 "d %02" PRId64 "h %02" PRId64 "m %02" PRId64 "s",
                         seconds / 86400, (seconds / 3600) % 24, (seconds / 60) % 60, seconds % 60);
    lv_label_set_text_fmt(widget("heap"), "%zu KB / %zu KB",
                         heap_caps_get_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024,
                         heap_caps_get_minimum_free_size(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024);
    lv_label_set_text_fmt(widget("largest"), "%zu KB",
                         heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT) / 1024);
    lv_label_set_text(widget("modules"), "Configuration unavailable");
    if (identity) {
        size_t linked = 0, available = 0;
        for (size_t i = 0; i < identity->module_count; ++i) {
            if (identity->modules[i].ble_confirmed) ++linked;
            if (!machine_module_unavailable_reason(&identity->modules[i])) ++available;
        }
        lv_label_set_text_fmt(widget("modules"), "%zu/%zu linked / %zu ready",
                             linked, identity->module_count, available);
    }
}

void display_ui_init(void)
{
    controller_ui_init("");
    lv_obj_t *previous = lv_screen_active();
    current_screen = SCREEN_BOOTING;
    screen = screen_create(current_screen);
    configASSERT(screen != NULL);
    lv_screen_load(screen);
    lv_obj_delete(previous);
}

void display_ui_update(const machine_state_snapshot_t *machine, const user_auth_snapshot_t *auth,
                       const machine_snapshot_t *identity)
{
    display_screen_t kind = screen_for(machine, auth);
    if (kind != current_screen) {
        lv_obj_t *next = screen_create(kind);
        configASSERT(next != NULL);
        lv_obj_t *previous = screen;
        screen = next;
        current_screen = kind;
        lv_screen_load(screen);
        lv_obj_delete(previous);
        if (kind == SCREEN_LOADING) start_loading_animation();
    }
    if (kind == SCREEN_LOADING || kind == SCREEN_SIGN_IN || kind == SCREEN_DISPENSING ||
        kind == SCREEN_ADMIN_MENU || kind == SCREEN_REFILL || kind == SCREEN_DIAGNOSIS) {
        const char *unit = identity && identity->device.name ? identity->device.name : "DISPENSER";
        lv_label_set_text(widget("footer_unit"), unit);
    }
    switch (kind) {
    case SCREEN_BOOTING:
        break;
    case SCREEN_ERROR:
        {
            lv_obj_t *reason = widget("reason");
            const char *text = machine->reason[0] ? machine->reason : "Unknown system fault";
            lv_point_t size;
            lv_text_get_size(&size, text, title_font, 0, 0, 344, LV_TEXT_FLAG_NONE);
            const lv_font_t *font = size.y > 140 ? heading_font : title_font;
            lv_text_get_size(&size, text, font, 0, 0, 344, LV_TEXT_FLAG_NONE);
            lv_obj_set_style_text_font(reason, size.y > 140 ? body_font : font, 0);
            lv_label_set_text(reason, text);
        }
        break;
    case SCREEN_SELECTION:
        update_selection(machine, auth, identity);
        break;
    case SCREEN_LOADING:
    case SCREEN_MAINTENANCE:
        set_message("message", machine->message);
        break;
    case SCREEN_SIGN_IN:
        set_message("message", machine->message[0] ? machine->message : "AWAITING SCAN");
        break;
    case SCREEN_DISPENSING:
        update_dispensing(machine, identity);
        break;
    case SCREEN_ADMIN_MENU:
        update_admin_menu(machine, auth);
        break;
    case SCREEN_REFILL:
        break;
    case SCREEN_DIAGNOSIS:
        update_diagnosis(machine, identity);
        break;
    }
}
