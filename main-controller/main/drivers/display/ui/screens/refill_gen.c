/**
 * @file refill_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "refill_gen.h"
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

lv_obj_t * refill_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "refill_#");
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
        lv_label_set_text(lv_label_0, "REFILL");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);
        lv_obj_set_style_text_font(lv_label_0, caption_font, 0);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_3, 22);
        lv_obj_set_y(lv_obj_3, 111);
        lv_obj_set_width(lv_obj_3, 76);
        lv_obj_set_height(lv_obj_3, 76);
        lv_obj_add_style(lv_obj_3, &panel_style, 0);
        lv_obj_add_style(lv_obj_3, &icon_tile_style, 0);
        lv_obj_t * lv_image_1 = lv_image_create(lv_obj_3);
        lv_image_set_src(lv_image_1, load_icon);
        lv_obj_set_align(lv_image_1, LV_ALIGN_CENTER);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "REFILL CAPSULES");
        lv_obj_set_x(lv_label_1, 114);
        lv_obj_set_y(lv_label_1, 113);
        lv_obj_add_style(lv_label_1, &eyebrow_style, 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "Top is open");
        lv_obj_set_x(lv_label_2, 114);
        lv_obj_set_y(lv_label_2, 134);
        lv_obj_add_style(lv_label_2, &title_style, 0);

        lv_obj_t * lv_obj_4 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_4, 0);
        lv_obj_set_y(lv_obj_4, 266);
        lv_obj_set_width(lv_obj_4, 480);
        lv_obj_set_height(lv_obj_4, 54);
        lv_obj_add_style(lv_obj_4, &panel_style, 0);
        lv_obj_add_style(lv_obj_4, &footer_style, 0);
        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_3, "OK or Cancel: return to admin menu");
        lv_obj_set_x(lv_label_3, 22);
        lv_obj_set_y(lv_label_3, 18);
        lv_obj_set_style_text_font(lv_label_3, caption_font, 0);

        lv_obj_t * footer_unit = lv_label_create(lv_obj_4);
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

