/**
 * @file admin_menu_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "admin_menu_gen.h"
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

lv_obj_t * admin_menu_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "admin_menu_#");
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

        lv_obj_t * user_name = lv_label_create(lv_obj_1);
        lv_obj_set_name(user_name, "user_name");
        lv_label_set_text(user_name, "Administrator");
        lv_obj_set_x(user_name, 82);
        lv_obj_set_y(user_name, 15);
        lv_obj_set_width(user_name, 250);
        lv_obj_set_height(user_name, 22);
        lv_label_set_long_mode(user_name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_font(user_name, name_font, 0);

        lv_obj_t * lv_obj_2 = lv_obj_create(lv_obj_1);
        lv_obj_set_x(lv_obj_2, 359);
        lv_obj_set_y(lv_obj_2, 14);
        lv_obj_set_width(lv_obj_2, 99);
        lv_obj_set_height(lv_obj_2, 24);
        lv_obj_add_style(lv_obj_2, &panel_style, 0);
        lv_obj_add_style(lv_obj_2, &pill_style, 0);
        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_2);
        lv_label_set_text(lv_label_0, "ADMIN MENU");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Administrator menu");
        lv_obj_set_x(lv_label_1, 22);
        lv_obj_set_y(lv_label_1, 65);
        lv_obj_set_style_text_font(lv_label_1, heading_font, 0);

        lv_obj_t * capsules_option = lv_obj_create(lv_obj_0);
        lv_obj_set_name(capsules_option, "capsules_option");
        lv_obj_set_x(capsules_option, 22);
        lv_obj_set_y(capsules_option, 105);
        lv_obj_set_width(capsules_option, 436);
        lv_obj_set_height(capsules_option, 42);
        lv_obj_set_style_bg_opa(capsules_option, 255, 0);
        lv_obj_set_style_bg_color(capsules_option, lv_color_hex(0xd5e6cf), 0);
        lv_obj_set_style_border_width(capsules_option, 2, 0);
        lv_obj_set_style_border_color(capsules_option, lv_color_hex(0xddbe65), 0);
        lv_obj_set_style_radius(capsules_option, 12, 0);
        lv_obj_set_style_pad_all(capsules_option, 0, 0);
        lv_obj_t * lv_image_1 = lv_image_create(capsules_option);
        lv_image_set_src(lv_image_1, capsule_small_icon);
        lv_obj_set_x(lv_image_1, 12);
        lv_obj_set_y(lv_image_1, 3);

        lv_obj_t * lv_label_2 = lv_label_create(capsules_option);
        lv_label_set_text(lv_label_2, "Capsules");
        lv_obj_set_x(lv_label_2, 62);
        lv_obj_set_y(lv_label_2, 1);
        lv_obj_add_style(lv_label_2, &section_style, 0);

        lv_obj_t * lv_label_3 = lv_label_create(capsules_option);
        lv_label_set_text(lv_label_3, "Select and dispense a capsule");
        lv_obj_set_x(lv_label_3, 62);
        lv_obj_set_y(lv_label_3, 24);
        lv_obj_set_style_text_font(lv_label_3, caption_font, 0);
        lv_obj_set_style_text_color(lv_label_3, lv_color_hex(0x50675b), 0);

        lv_obj_t * refill_option = lv_obj_create(lv_obj_0);
        lv_obj_set_name(refill_option, "refill_option");
        lv_obj_set_x(refill_option, 22);
        lv_obj_set_y(refill_option, 155);
        lv_obj_set_width(refill_option, 436);
        lv_obj_set_height(refill_option, 42);
        lv_obj_set_style_bg_opa(refill_option, 255, 0);
        lv_obj_set_style_bg_color(refill_option, lv_color_hex(0xf7f1de), 0);
        lv_obj_set_style_border_width(refill_option, 1, 0);
        lv_obj_set_style_border_color(refill_option, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_radius(refill_option, 12, 0);
        lv_obj_set_style_pad_all(refill_option, 0, 0);
        lv_obj_t * lv_image_2 = lv_image_create(refill_option);
        lv_image_set_src(lv_image_2, load_icon);
        lv_obj_set_x(lv_image_2, 10);
        lv_obj_set_y(lv_image_2, 1);

        lv_obj_t * lv_label_4 = lv_label_create(refill_option);
        lv_label_set_text(lv_label_4, "Refill capsules");
        lv_obj_set_x(lv_label_4, 62);
        lv_obj_set_y(lv_label_4, 1);
        lv_obj_add_style(lv_label_4, &section_style, 0);

        lv_obj_t * lv_label_5 = lv_label_create(refill_option);
        lv_label_set_text(lv_label_5, "Mock: open the machine top");
        lv_obj_set_x(lv_label_5, 62);
        lv_obj_set_y(lv_label_5, 24);
        lv_obj_set_style_text_font(lv_label_5, caption_font, 0);
        lv_obj_set_style_text_color(lv_label_5, lv_color_hex(0x50675b), 0);

        lv_obj_t * diagnosis_option = lv_obj_create(lv_obj_0);
        lv_obj_set_name(diagnosis_option, "diagnosis_option");
        lv_obj_set_x(diagnosis_option, 22);
        lv_obj_set_y(diagnosis_option, 205);
        lv_obj_set_width(diagnosis_option, 436);
        lv_obj_set_height(diagnosis_option, 42);
        lv_obj_set_style_bg_opa(diagnosis_option, 255, 0);
        lv_obj_set_style_bg_color(diagnosis_option, lv_color_hex(0xf7f1de), 0);
        lv_obj_set_style_border_width(diagnosis_option, 1, 0);
        lv_obj_set_style_border_color(diagnosis_option, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_radius(diagnosis_option, 12, 0);
        lv_obj_set_style_pad_all(diagnosis_option, 0, 0);
        lv_obj_t * lv_image_3 = lv_image_create(diagnosis_option);
        lv_image_set_src(lv_image_3, load_icon);
        lv_obj_set_x(lv_image_3, 10);
        lv_obj_set_y(lv_image_3, 1);

        lv_obj_t * lv_label_6 = lv_label_create(diagnosis_option);
        lv_label_set_text(lv_label_6, "Diagnosis");
        lv_obj_set_x(lv_label_6, 62);
        lv_obj_set_y(lv_label_6, 1);
        lv_obj_add_style(lv_label_6, &section_style, 0);

        lv_obj_t * lv_label_7 = lv_label_create(diagnosis_option);
        lv_label_set_text(lv_label_7, "Live connectivity and runtime information");
        lv_obj_set_x(lv_label_7, 62);
        lv_obj_set_y(lv_label_7, 24);
        lv_obj_set_style_text_font(lv_label_7, caption_font, 0);
        lv_obj_set_style_text_color(lv_label_7, lv_color_hex(0x50675b), 0);

        lv_obj_t * message = lv_label_create(lv_obj_0);
        lv_obj_set_name(message, "message");
        lv_label_set_text(message, "");
        lv_obj_set_x(message, 22);
        lv_obj_set_y(message, 248);
        lv_obj_set_width(message, 436);
        lv_obj_set_height(message, 17);
        lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_font(message, caption_font, 0);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_3, 0);
        lv_obj_set_y(lv_obj_3, 266);
        lv_obj_set_width(lv_obj_3, 480);
        lv_obj_set_height(lv_obj_3, 54);
        lv_obj_add_style(lv_obj_3, &panel_style, 0);
        lv_obj_add_style(lv_obj_3, &footer_style, 0);
        lv_obj_t * lv_label_8 = lv_label_create(lv_obj_3);
        lv_label_set_text(lv_label_8, "Rotate: select / OK: open / Cancel: sign out");
        lv_obj_set_x(lv_label_8, 22);
        lv_obj_set_y(lv_label_8, 18);
        lv_obj_set_style_text_font(lv_label_8, caption_font, 0);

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

