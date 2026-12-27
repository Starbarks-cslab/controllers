/**
 * @file diagnosis_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "diagnosis_gen.h"
#include "../controller_ui.h"

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/***********************
 *  STATIC VARIABLES
 **********************/

/***********************
 *  STATIC PROTOTYPES
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

lv_obj_t * diagnosis_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "diagnosis_#");
        lv_obj_set_width(lv_obj_0, 480);
        lv_obj_set_height(lv_obj_0, 320);
        lv_obj_set_scrollbar_mode(lv_obj_0, LV_SCROLLBAR_MODE_OFF);

        lv_obj_add_style(lv_obj_0, &screen_style, 0);
        lv_obj_t * lv_obj_1 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_1, 0);
        lv_obj_set_y(lv_obj_1, 0);
        lv_obj_set_width(lv_obj_1, 480);
        lv_obj_set_height(lv_obj_1, 52);
        lv_obj_add_style(lv_obj_1, &panel_style, 0);
        lv_obj_add_style(lv_obj_1, &header_style, 0);
        lv_obj_t * lv_image_0 = lv_image_create(lv_obj_1);
        lv_image_set_src(lv_image_0, logo_header);
        lv_obj_set_x(lv_image_0, 22);
        lv_obj_set_y(lv_image_0, 6);

        lv_obj_t * lv_obj_2 = lv_obj_create(lv_obj_1);
        lv_obj_set_x(lv_obj_2, 359);
        lv_obj_set_y(lv_obj_2, 14);
        lv_obj_set_width(lv_obj_2, 99);
        lv_obj_set_height(lv_obj_2, 24);
        lv_obj_add_style(lv_obj_2, &panel_style, 0);
        lv_obj_add_style(lv_obj_2, &pill_style, 0);
        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_2);
        lv_label_set_text(lv_label_0, "DIAGNOSIS");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Diagnosis");
        lv_obj_set_x(lv_label_1, 22);
        lv_obj_set_y(lv_label_1, 65);
        lv_obj_set_style_text_font(lv_label_1, heading_font, 0);

        lv_obj_t * state = lv_label_create(lv_obj_0);
        lv_obj_set_name(state, "state");
        lv_label_set_text(state, "Live runtime information");
        lv_obj_set_x(state, 164);
        lv_obj_set_y(state, 73);
        lv_obj_set_width(state, 294);
        lv_obj_set_height(state, 20);
        lv_label_set_long_mode(state, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(state, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_add_style(state, &body_style, 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "WI-FI / SIGNAL");
        lv_obj_set_x(lv_label_2, 22);
        lv_obj_set_y(lv_label_2, 105);
        lv_obj_add_style(lv_label_2, &eyebrow_style, 0);

        lv_obj_t * wifi = lv_label_create(lv_obj_0);
        lv_obj_set_name(wifi, "wifi");
        lv_label_set_text(wifi, "Unavailable");
        lv_obj_set_x(wifi, 22);
        lv_obj_set_y(wifi, 122);
        lv_obj_set_width(wifi, 210);
        lv_obj_set_height(wifi, 20);
        lv_label_set_long_mode(wifi, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_3, "IP ADDRESS");
        lv_obj_set_x(lv_label_3, 248);
        lv_obj_set_y(lv_label_3, 105);
        lv_obj_add_style(lv_label_3, &eyebrow_style, 0);

        lv_obj_t * ip = lv_label_create(lv_obj_0);
        lv_obj_set_name(ip, "ip");
        lv_label_set_text(ip, "Unavailable");
        lv_obj_set_x(ip, 248);
        lv_obj_set_y(ip, 122);
        lv_obj_set_width(ip, 210);
        lv_obj_set_height(ip, 20);
        lv_label_set_long_mode(ip, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_4 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_4, "MQTT BROKER");
        lv_obj_set_x(lv_label_4, 22);
        lv_obj_set_y(lv_label_4, 145);
        lv_obj_add_style(lv_label_4, &eyebrow_style, 0);

        lv_obj_t * mqtt = lv_label_create(lv_obj_0);
        lv_obj_set_name(mqtt, "mqtt");
        lv_label_set_text(mqtt, "Not connected");
        lv_obj_set_x(mqtt, 22);
        lv_obj_set_y(mqtt, 162);
        lv_obj_set_width(mqtt, 210);
        lv_obj_set_height(mqtt, 20);
        lv_label_set_long_mode(mqtt, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_5 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_5, "BLUETOOTH");
        lv_obj_set_x(lv_label_5, 248);
        lv_obj_set_y(lv_label_5, 145);
        lv_obj_add_style(lv_label_5, &eyebrow_style, 0);

        lv_obj_t * ble = lv_label_create(lv_obj_0);
        lv_obj_set_name(ble, "ble");
        lv_label_set_text(ble, "Not ready");
        lv_obj_set_x(ble, 248);
        lv_obj_set_y(ble, 162);
        lv_obj_set_width(ble, 210);
        lv_obj_set_height(ble, 20);
        lv_label_set_long_mode(ble, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_6 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_6, "UPTIME SINCE BOOT");
        lv_obj_set_x(lv_label_6, 22);
        lv_obj_set_y(lv_label_6, 185);
        lv_obj_add_style(lv_label_6, &eyebrow_style, 0);

        lv_obj_t * uptime = lv_label_create(lv_obj_0);
        lv_obj_set_name(uptime, "uptime");
        lv_label_set_text(uptime, "Unavailable");
        lv_obj_set_x(uptime, 22);
        lv_obj_set_y(uptime, 202);
        lv_obj_set_width(uptime, 210);
        lv_obj_set_height(uptime, 20);
        lv_label_set_long_mode(uptime, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_7 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_7, "MODULES");
        lv_obj_set_x(lv_label_7, 248);
        lv_obj_set_y(lv_label_7, 185);
        lv_obj_add_style(lv_label_7, &eyebrow_style, 0);

        lv_obj_t * modules = lv_label_create(lv_obj_0);
        lv_obj_set_name(modules, "modules");
        lv_label_set_text(modules, "Configuration unavailable");
        lv_obj_set_x(modules, 248);
        lv_obj_set_y(modules, 202);
        lv_obj_set_width(modules, 210);
        lv_obj_set_height(modules, 20);
        lv_label_set_long_mode(modules, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_8 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_8, "INTERNAL HEAP / MINIMUM");
        lv_obj_set_x(lv_label_8, 22);
        lv_obj_set_y(lv_label_8, 225);
        lv_obj_add_style(lv_label_8, &eyebrow_style, 0);

        lv_obj_t * heap = lv_label_create(lv_obj_0);
        lv_obj_set_name(heap, "heap");
        lv_label_set_text(heap, "Unavailable");
        lv_obj_set_x(heap, 22);
        lv_obj_set_y(heap, 242);
        lv_obj_set_width(heap, 210);
        lv_obj_set_height(heap, 20);
        lv_label_set_long_mode(heap, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_label_9 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_9, "LARGEST FREE BLOCK");
        lv_obj_set_x(lv_label_9, 248);
        lv_obj_set_y(lv_label_9, 225);
        lv_obj_add_style(lv_label_9, &eyebrow_style, 0);

        lv_obj_t * largest = lv_label_create(lv_obj_0);
        lv_obj_set_name(largest, "largest");
        lv_label_set_text(largest, "Unavailable");
        lv_obj_set_x(largest, 248);
        lv_obj_set_y(largest, 242);
        lv_obj_set_width(largest, 210);
        lv_obj_set_height(largest, 20);
        lv_label_set_long_mode(largest, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_3, 0);
        lv_obj_set_y(lv_obj_3, 266);
        lv_obj_set_width(lv_obj_3, 480);
        lv_obj_set_height(lv_obj_3, 54);
        lv_obj_add_style(lv_obj_3, &panel_style, 0);
        lv_obj_add_style(lv_obj_3, &footer_style, 0);
        lv_obj_t * lv_label_10 = lv_label_create(lv_obj_3);
        lv_label_set_text(lv_label_10, "OK or Cancel: return to admin menu");
        lv_obj_set_x(lv_label_10, 22);
        lv_obj_set_y(lv_label_10, 18);
        lv_obj_set_style_text_font(lv_label_10, caption_font, 0);

        lv_obj_t * footer_unit = lv_label_create(lv_obj_3);
        lv_obj_set_name(footer_unit, "footer_unit");
        lv_label_set_text(footer_unit, "DISPENSER");
        lv_obj_set_align(footer_unit, LV_ALIGN_TOP_RIGHT);
        lv_obj_set_x(footer_unit, -22);
        lv_obj_set_y(footer_unit, 18);
        lv_obj_set_width(footer_unit, 120);
        lv_obj_set_height(footer_unit, 20);
        lv_label_set_long_mode(footer_unit, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_align(footer_unit, LV_TEXT_ALIGN_RIGHT, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

