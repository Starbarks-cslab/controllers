/**
 * @file capsule_select_gen.c
 * @brief Template source file for LVGL objects
 */

/*********************
 *      INCLUDES
 *********************/

#include "capsule_select_gen.h"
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

lv_obj_t * capsule_select_create(void)
{
    LV_TRACE_OBJ_CREATE("begin");


    lv_obj_t * the_root = NULL;

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        lv_obj_t * lv_obj_0 = lv_obj_create(NULL);
        lv_obj_set_name_static(lv_obj_0, "capsule_select_#");
        lv_obj_set_flex_flow(lv_obj_0, LV_FLEX_FLOW_COLUMN);

        lv_obj_add_style(lv_obj_0, &screen_style, 0);
        lv_obj_t * user_name = lv_label_create(lv_obj_0);
        lv_obj_set_name(user_name, "user_name");
        lv_label_set_text(user_name, "");
        lv_obj_set_width(user_name, lv_pct(100));
        lv_label_set_long_mode(user_name, LV_LABEL_LONG_MODE_WRAP);

        lv_obj_t * budget = lv_label_create(lv_obj_0);
        lv_obj_set_name(budget, "budget");
        lv_label_set_text(budget, "");
        lv_obj_set_width(budget, lv_pct(100));
        lv_label_set_long_mode(budget, LV_LABEL_LONG_MODE_WRAP);

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_0, "Selected capsule");
        lv_obj_add_style(lv_label_0, &title_style, 0);

        lv_obj_t * selected = lv_label_create(lv_obj_0);
        lv_obj_set_name(selected, "selected");
        lv_label_set_text(selected, "");
        lv_obj_set_width(selected, lv_pct(100));
        lv_label_set_long_mode(selected, LV_LABEL_LONG_MODE_WRAP);

        lv_obj_t * message = lv_label_create(lv_obj_0);
        lv_obj_set_name(message, "message");
        lv_label_set_text(message, "");
        lv_obj_set_width(message, lv_pct(100));
        lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_WRAP);
        lv_obj_set_style_text_color(message, lv_color_hex(0xffc878), 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Other capsules");
        lv_obj_add_style(lv_label_1, &title_style, 0);

        lv_obj_t * alternatives = lv_obj_create(lv_obj_0);
        lv_obj_set_name(alternatives, "alternatives");
        lv_obj_set_width(alternatives, lv_pct(100));
        lv_obj_set_flex_grow(alternatives, 1);
        lv_obj_set_flex_flow(alternatives, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_bg_opa(alternatives, 0, 0);
        lv_obj_set_style_border_width(alternatives, 0, 0);
        lv_obj_set_style_pad_all(alternatives, 0, 0);
        lv_obj_set_style_pad_row(alternatives, 12, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

