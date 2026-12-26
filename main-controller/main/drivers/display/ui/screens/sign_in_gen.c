/**
 * @file sign_in_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "sign_in_gen.h"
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

lv_obj_t * sign_in_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "sign_in_#");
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
        lv_obj_set_x(lv_obj_2, 381);
        lv_obj_set_y(lv_obj_2, 14);
        lv_obj_set_width(lv_obj_2, 77);
        lv_obj_set_height(lv_obj_2, 24);
        lv_obj_add_style(lv_obj_2, &panel_style, 0);
        lv_obj_add_style(lv_obj_2, &pill_style, 0);
        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_2);
        lv_obj_set_x(lv_obj_3, 10);
        lv_obj_set_y(lv_obj_3, 10);
        lv_obj_set_width(lv_obj_3, 5);
        lv_obj_set_height(lv_obj_3, 5);
        lv_obj_set_style_radius(lv_obj_3, 5, 0);
        lv_obj_set_style_bg_color(lv_obj_3, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_bg_opa(lv_obj_3, 255, 0);
        lv_obj_set_style_border_width(lv_obj_3, 0, 0);

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_2);
        lv_label_set_text(lv_label_0, "SIGN-IN");
        lv_obj_set_x(lv_label_0, 21);
        lv_obj_set_y(lv_label_0, 3);

        lv_obj_t * lv_obj_4 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_4, 22);
        lv_obj_set_y(lv_obj_4, 97);
        lv_obj_set_width(lv_obj_4, 76);
        lv_obj_set_height(lv_obj_4, 76);
        lv_obj_add_style(lv_obj_4, &panel_style, 0);
        lv_obj_add_style(lv_obj_4, &icon_tile_style, 0);
        lv_obj_t * lv_image_1 = lv_image_create(lv_obj_4);
        lv_image_set_src(lv_image_1, badge_icon);
        lv_obj_set_align(lv_image_1, LV_ALIGN_CENTER);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "ACCESS REQUIRED");
        lv_obj_set_x(lv_label_1, 114);
        lv_obj_set_y(lv_label_1, 95);
        lv_obj_add_style(lv_label_1, &eyebrow_style, 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "Scan your badge");
        lv_obj_set_x(lv_label_2, 114);
        lv_obj_set_y(lv_label_2, 113);
        lv_obj_add_style(lv_label_2, &title_style, 0);

        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_3, "Hold your access badge near the reader to sign in.");
        lv_obj_set_x(lv_label_3, 114);
        lv_obj_set_y(lv_label_3, 155);
        lv_obj_set_width(lv_label_3, 344);
        lv_label_set_long_mode(lv_label_3, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_add_style(lv_label_3, &body_style, 0);

        lv_obj_t * lv_obj_5 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_5, 22);
        lv_obj_set_y(lv_obj_5, 185);
        lv_obj_set_width(lv_obj_5, 436);
        lv_obj_set_height(lv_obj_5, 36);
        lv_obj_set_style_border_color(lv_obj_5, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_border_width(lv_obj_5, 1, 0);
        lv_obj_set_style_radius(lv_obj_5, 14, 0);
        lv_obj_add_style(lv_obj_5, &panel_style, 0);
        lv_obj_t * lv_label_4 = lv_label_create(lv_obj_5);
        lv_label_set_text(lv_label_4, "Badge reader");
        lv_obj_set_x(lv_label_4, 12);
        lv_obj_set_y(lv_label_4, 8);
        lv_obj_set_style_text_font(lv_label_4, name_font, 0);
        lv_obj_set_style_text_color(lv_label_4, lv_color_hex(0x073e2d), 0);

        lv_obj_t * message = lv_label_create(lv_obj_5);
        lv_obj_set_name(message, "message");
        lv_label_set_text(message, "AWAITING SCAN");
        lv_obj_set_x(message, 119);
        lv_obj_set_y(message, 9);
        lv_obj_set_width(message, 304);
        lv_obj_set_height(message, 24);
        lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_RIGHT, 0);
        lv_obj_add_style(message, &eyebrow_style, 0);

        lv_obj_t * lv_obj_6 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_6, 0);
        lv_obj_set_y(lv_obj_6, 266);
        lv_obj_set_width(lv_obj_6, 480);
        lv_obj_set_height(lv_obj_6, 54);
        lv_obj_add_style(lv_obj_6, &panel_style, 0);
        lv_obj_add_style(lv_obj_6, &footer_style, 0);
        lv_obj_t * lv_label_5 = lv_label_create(lv_obj_6);
        lv_label_set_text(lv_label_5, "Badge reader ready");
        lv_obj_set_x(lv_label_5, 22);
        lv_obj_set_y(lv_label_5, 18);

        lv_obj_t * footer_unit = lv_label_create(lv_obj_6);
        lv_obj_set_name(footer_unit, "footer_unit");
        lv_label_set_text(footer_unit, "UNIT 01");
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

