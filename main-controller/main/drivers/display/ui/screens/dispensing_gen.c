/**
 * @file dispensing_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "dispensing_gen.h"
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

lv_obj_t * dispensing_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "dispensing_#");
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
        lv_obj_set_x(lv_obj_2, 355);
        lv_obj_set_y(lv_obj_2, 14);
        lv_obj_set_width(lv_obj_2, 103);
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
        lv_label_set_text(lv_label_0, "DISPENSING");
        lv_obj_set_x(lv_label_0, 21);
        lv_obj_set_y(lv_label_0, 3);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Preparing your capsule");
        lv_obj_set_x(lv_label_1, 22);
        lv_obj_set_y(lv_label_1, 65);
        lv_obj_set_style_text_font(lv_label_1, heading_font, 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "Checking Balance");
        lv_obj_set_x(lv_label_2, 22);
        lv_obj_set_y(lv_label_2, 89);

        lv_obj_t * balance_status = lv_label_create(lv_obj_0);
        lv_obj_set_name(balance_status, "balance_status");
        lv_label_set_text(balance_status, "IN PROGRESS");
        lv_obj_set_align(balance_status, LV_ALIGN_TOP_RIGHT);
        lv_obj_set_x(balance_status, -22);
        lv_obj_set_y(balance_status, 95);
        lv_obj_set_style_text_font(balance_status, caption_font, 0);
        lv_obj_set_style_text_color(balance_status, lv_color_hex(0x238a53), 0);

        lv_obj_t * balance_progress = lv_bar_create(lv_obj_0);
        lv_obj_set_name(balance_progress, "balance_progress");
        lv_obj_set_x(balance_progress, 22);
        lv_obj_set_y(balance_progress, 116);
        lv_obj_set_width(balance_progress, 436);
        lv_obj_set_height(balance_progress, 8);
        lv_bar_set_value(balance_progress, 100, false);
        lv_obj_add_style(balance_progress, &progress_track, 0);
        lv_obj_add_style(balance_progress, &progress_active, LV_PART_INDICATOR);

        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_3, "Dispensing Capsule");
        lv_obj_set_x(lv_label_3, 22);
        lv_obj_set_y(lv_label_3, 137);

        lv_obj_t * dispense_status = lv_label_create(lv_obj_0);
        lv_obj_set_name(dispense_status, "dispense_status");
        lv_label_set_text(dispense_status, "WAITING");
        lv_obj_set_align(dispense_status, LV_ALIGN_TOP_RIGHT);
        lv_obj_set_x(dispense_status, -22);
        lv_obj_set_y(dispense_status, 143);
        lv_obj_set_style_text_font(dispense_status, caption_font, 0);
        lv_obj_set_style_text_color(dispense_status, lv_color_hex(0x50675b), 0);

        lv_obj_t * dispense_progress = lv_bar_create(lv_obj_0);
        lv_obj_set_name(dispense_progress, "dispense_progress");
        lv_obj_set_x(dispense_progress, 22);
        lv_obj_set_y(dispense_progress, 164);
        lv_obj_set_width(dispense_progress, 436);
        lv_obj_set_height(dispense_progress, 8);
        lv_bar_set_value(dispense_progress, 0, false);
        lv_obj_add_style(dispense_progress, &progress_track, 0);
        lv_obj_add_style(dispense_progress, &progress_active, LV_PART_INDICATOR);

        lv_obj_t * lv_label_4 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_4, "Validating");
        lv_obj_set_x(lv_label_4, 22);
        lv_obj_set_y(lv_label_4, 185);

        lv_obj_t * validation_status = lv_label_create(lv_obj_0);
        lv_obj_set_name(validation_status, "validation_status");
        lv_label_set_text(validation_status, "WAITING");
        lv_obj_set_align(validation_status, LV_ALIGN_TOP_RIGHT);
        lv_obj_set_x(validation_status, -22);
        lv_obj_set_y(validation_status, 191);
        lv_obj_set_style_text_font(validation_status, caption_font, 0);
        lv_obj_set_style_text_color(validation_status, lv_color_hex(0x50675b), 0);

        lv_obj_t * validation_progress = lv_bar_create(lv_obj_0);
        lv_obj_set_name(validation_progress, "validation_progress");
        lv_obj_set_x(validation_progress, 22);
        lv_obj_set_y(validation_progress, 212);
        lv_obj_set_width(validation_progress, 436);
        lv_obj_set_height(validation_progress, 8);
        lv_bar_set_value(validation_progress, 0, false);
        lv_obj_add_style(validation_progress, &progress_track, 0);
        lv_obj_add_style(validation_progress, &progress_active, LV_PART_INDICATOR);

        lv_obj_t * message = lv_label_create(lv_obj_0);
        lv_obj_set_name(message, "message");
        lv_label_set_text(message, "Please wait while we check your balance.");
        lv_obj_set_x(message, 22);
        lv_obj_set_y(message, 235);
        lv_obj_set_width(message, 436);
        lv_obj_set_height(message, 28);
        lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_add_style(message, &body_style, 0);

        lv_obj_t * lv_obj_4 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_4, 0);
        lv_obj_set_y(lv_obj_4, 266);
        lv_obj_set_width(lv_obj_4, 480);
        lv_obj_set_height(lv_obj_4, 54);
        lv_obj_add_style(lv_obj_4, &panel_style, 0);
        lv_obj_add_style(lv_obj_4, &footer_style, 0);
        lv_obj_t * dispense_capsule = lv_label_create(lv_obj_4);
        lv_obj_set_name(dispense_capsule, "dispense_capsule");
        lv_label_set_text(dispense_capsule, "Bay A • 1 capsule");
        lv_obj_set_x(dispense_capsule, 22);
        lv_obj_set_y(dispense_capsule, 18);
        lv_obj_set_width(dispense_capsule, 290);
        lv_obj_set_height(dispense_capsule, 20);
        lv_label_set_long_mode(dispense_capsule, LV_LABEL_LONG_MODE_DOTS);

        lv_obj_t * footer_unit = lv_label_create(lv_obj_4);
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

