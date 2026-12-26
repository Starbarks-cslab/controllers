/**
 * @file maintenance_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "maintenance_gen.h"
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

lv_obj_t * maintenance_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "maintenance_#");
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
        lv_obj_set_x(lv_obj_2, 335);
        lv_obj_set_y(lv_obj_2, 14);
        lv_obj_set_width(lv_obj_2, 123);
        lv_obj_set_height(lv_obj_2, 24);
        lv_obj_add_style(lv_obj_2, &panel_style, 0);
        lv_obj_add_style(lv_obj_2, &pill_style, 0);
        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_2);
        lv_label_set_text(lv_label_0, "MAINTENANCE");
        lv_obj_set_align(lv_label_0, LV_ALIGN_CENTER);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_3, 22);
        lv_obj_set_y(lv_obj_3, 121);
        lv_obj_set_width(lv_obj_3, 76);
        lv_obj_set_height(lv_obj_3, 76);
        lv_obj_set_style_bg_color(lv_obj_3, lv_color_hex(0x073e2d), 0);
        lv_obj_set_style_bg_opa(lv_obj_3, 255, 0);
        lv_obj_set_style_radius(lv_obj_3, 22, 0);
        lv_obj_set_style_border_width(lv_obj_3, 0, 0);
        lv_obj_set_style_pad_all(lv_obj_3, 0, 0);
        lv_obj_t * lv_image_1 = lv_image_create(lv_obj_3);
        lv_image_set_src(lv_image_1, warn_icon);
        lv_obj_set_align(lv_image_1, LV_ALIGN_CENTER);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "OUT OF SERVICE");
        lv_obj_set_x(lv_label_1, 114);
        lv_obj_set_y(lv_label_1, 117);
        lv_obj_add_style(lv_label_1, &eyebrow_style, 0);

        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_2, "Maintenance");
        lv_obj_set_x(lv_label_2, 114);
        lv_obj_set_y(lv_label_2, 138);
        lv_obj_add_style(lv_label_2, &title_style, 0);

        lv_obj_t * message = lv_label_create(lv_obj_0);
        lv_obj_set_name(message, "message");
        lv_label_set_text(message, "");
        lv_obj_set_x(message, 114);
        lv_obj_set_y(message, 182);
        lv_obj_set_width(message, 344);
        lv_obj_set_height(message, 85);
        lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_add_style(message, &body_style, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

