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

        lv_obj_t * user_pill = lv_obj_create(lv_obj_1);
        lv_obj_set_name(user_pill, "user_pill");
        lv_obj_set_x(user_pill, 250);
        lv_obj_set_y(user_pill, 13);
        lv_obj_set_width(user_pill, 71);
        lv_obj_set_height(user_pill, 26);
        lv_obj_add_style(user_pill, &panel_style, 0);
        lv_obj_add_style(user_pill, &pill_style, 0);
        lv_obj_t * lv_image_1 = lv_image_create(user_pill);
        lv_image_set_src(lv_image_1, user_icon);
        lv_obj_set_x(lv_image_1, 11);
        lv_obj_set_y(lv_image_1, 5);

        lv_obj_t * user_name = lv_label_create(user_pill);
        lv_obj_set_name(user_name, "user_name");
        lv_label_set_text(user_name, "Alex");
        lv_obj_set_x(user_name, 32);
        lv_obj_set_y(user_name, 3);
        lv_obj_set_width(user_name, 35);
        lv_obj_set_height(user_name, 22);
        lv_label_set_long_mode(user_name, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_font(user_name, name_font, 0);

        lv_obj_t * lv_obj_2 = lv_obj_create(lv_obj_1);
        lv_obj_set_x(lv_obj_2, 333);
        lv_obj_set_y(lv_obj_2, 14);
        lv_obj_set_width(lv_obj_2, 1);
        lv_obj_set_height(lv_obj_2, 23);
        lv_obj_set_style_bg_color(lv_obj_2, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_bg_opa(lv_obj_2, 255, 0);
        lv_obj_set_style_border_width(lv_obj_2, 0, 0);

        lv_obj_t * lv_label_0 = lv_label_create(lv_obj_1);
        lv_label_set_text(lv_label_0, "BUDGET LEFT");
        lv_obj_set_x(lv_label_0, 341);
        lv_obj_set_y(lv_label_0, 18);
        lv_obj_set_style_text_font(lv_label_0, caption_font, 0);

        lv_obj_t * lv_obj_3 = lv_obj_create(lv_obj_1);
        lv_obj_set_x(lv_obj_3, 421);
        lv_obj_set_y(lv_obj_3, 14);
        lv_obj_set_width(lv_obj_3, 31);
        lv_obj_set_height(lv_obj_3, 24);
        lv_obj_set_style_bg_color(lv_obj_3, lv_color_hex(0xf7f1de), 0);
        lv_obj_set_style_bg_opa(lv_obj_3, 255, 0);
        lv_obj_set_style_radius(lv_obj_3, 6, 0);
        lv_obj_add_style(lv_obj_3, &panel_style, 0);
        lv_obj_t * budget = lv_label_create(lv_obj_3);
        lv_obj_set_name(budget, "budget");
        lv_label_set_text(budget, "10");
        lv_obj_set_width(budget, 27);
        lv_label_set_long_mode(budget, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(budget, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_align(budget, LV_ALIGN_CENTER);
        lv_obj_add_style(budget, &section_style, 0);

        lv_obj_t * lv_label_1 = lv_label_create(lv_obj_0);
        lv_label_set_text(lv_label_1, "Choose a capsule");
        lv_obj_set_align(lv_label_1, LV_ALIGN_TOP_MID);
        lv_obj_set_y(lv_label_1, 63);
        lv_obj_add_style(lv_label_1, &section_style, 0);

        lv_obj_t * previous_card = lv_image_create(lv_obj_0);
        lv_obj_set_name(previous_card, "previous_card");
        lv_image_set_src(previous_card, available_card);
        lv_obj_set_x(previous_card, 104);
        lv_obj_set_y(previous_card, 108);

        lv_obj_t * previous_icon = lv_image_create(lv_obj_0);
        lv_obj_set_name(previous_icon, "previous_icon");
        lv_image_set_src(previous_icon, capsule_small_icon);
        lv_obj_set_x(previous_icon, 129);
        lv_obj_set_y(previous_icon, 140);

        lv_obj_t * next_card = lv_image_create(lv_obj_0);
        lv_obj_set_name(next_card, "next_card");
        lv_image_set_src(next_card, unavailable_card);
        lv_obj_set_x(next_card, 296);
        lv_obj_set_y(next_card, 108);

        lv_obj_t * next_icon = lv_image_create(lv_obj_0);
        lv_obj_set_name(next_icon, "next_icon");
        lv_image_set_src(next_icon, cross_icon);
        lv_obj_set_x(next_icon, 319);
        lv_obj_set_y(next_icon, 146);

        lv_obj_t * selected_card = lv_image_create(lv_obj_0);
        lv_obj_set_name(selected_card, "selected_card");
        lv_image_set_src(selected_card, selected_card_image);
        lv_obj_set_x(selected_card, 183);
        lv_obj_set_y(selected_card, 100);

        lv_obj_t * selected_icon = lv_image_create(lv_obj_0);
        lv_obj_set_name(selected_icon, "selected_icon");
        lv_image_set_src(selected_icon, capsule_icon);
        lv_obj_set_x(selected_icon, 216);
        lv_obj_set_y(selected_icon, 134);

        lv_obj_t * previous_name = lv_label_create(lv_obj_0);
        lv_obj_set_name(previous_name, "previous_name");
        lv_label_set_text(previous_name, "Bay B");
        lv_obj_set_x(previous_name, 86);
        lv_obj_set_y(previous_name, 220);
        lv_obj_set_width(previous_name, 96);
        lv_obj_set_height(previous_name, 25);
        lv_label_set_long_mode(previous_name, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(previous_name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(previous_name, name_font, 0);

        lv_obj_t * selected = lv_label_create(lv_obj_0);
        lv_obj_set_name(selected, "selected");
        lv_label_set_text(selected, "Bay A");
        lv_obj_set_x(selected, 183);
        lv_obj_set_y(selected, 219);
        lv_obj_set_width(selected, 113);
        lv_obj_set_height(selected, 26);
        lv_label_set_long_mode(selected, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(selected, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_add_style(selected, &section_style, 0);

        lv_obj_t * next_name = lv_label_create(lv_obj_0);
        lv_obj_set_name(next_name, "next_name");
        lv_label_set_text(next_name, "Bay C");
        lv_obj_set_x(next_name, 301);
        lv_obj_set_y(next_name, 220);
        lv_obj_set_width(next_name, 96);
        lv_obj_set_height(next_name, 25);
        lv_label_set_long_mode(next_name, LV_LABEL_LONG_MODE_SCROLL_CIRCULAR);
        lv_obj_set_style_text_align(next_name, LV_TEXT_ALIGN_CENTER, 0);
        lv_obj_set_style_text_font(next_name, name_font, 0);

        lv_obj_t * message = lv_label_create(lv_obj_0);
        lv_obj_set_name(message, "message");
        lv_label_set_text(message, "");
        lv_obj_set_x(message, 22);
        lv_obj_set_y(message, 247);
        lv_obj_set_width(message, 436);
        lv_obj_set_height(message, 17);
        lv_label_set_long_mode(message, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_set_style_text_font(message, caption_font, 0);
        lv_obj_set_style_text_align(message, LV_TEXT_ALIGN_CENTER, 0);

        lv_obj_t * lv_obj_4 = lv_obj_create(lv_obj_0);
        lv_obj_set_x(lv_obj_4, 0);
        lv_obj_set_y(lv_obj_4, 266);
        lv_obj_set_width(lv_obj_4, 480);
        lv_obj_set_height(lv_obj_4, 54);
        lv_obj_set_style_bg_color(lv_obj_4, lv_color_hex(0xedf0e3), 0);
        lv_obj_set_style_bg_opa(lv_obj_4, 255, 0);
        lv_obj_add_style(lv_obj_4, &panel_style, 0);
        lv_obj_add_style(lv_obj_4, &footer_style, 0);
        lv_obj_t * lv_label_2 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_2, "STRENGTH");
        lv_obj_set_x(lv_label_2, 22);
        lv_obj_set_y(lv_label_2, 10);
        lv_obj_set_style_text_font(lv_label_2, caption_font, 0);

        lv_obj_t * lv_label_3 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_3, "—");
        lv_obj_set_x(lv_label_3, 22);
        lv_obj_set_y(lv_label_3, 23);
        lv_obj_add_style(lv_label_3, &section_style, 0);

        lv_obj_t * lv_obj_5 = lv_obj_create(lv_obj_4);
        lv_obj_set_x(lv_obj_5, 102);
        lv_obj_set_y(lv_obj_5, 14);
        lv_obj_set_width(lv_obj_5, 1);
        lv_obj_set_height(lv_obj_5, 26);
        lv_obj_set_style_bg_color(lv_obj_5, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_bg_opa(lv_obj_5, 255, 0);
        lv_obj_set_style_border_width(lv_obj_5, 0, 0);

        lv_obj_t * lv_label_4 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_4, "CAFFEINE");
        lv_obj_set_x(lv_label_4, 113);
        lv_obj_set_y(lv_label_4, 10);
        lv_obj_set_style_text_font(lv_label_4, caption_font, 0);

        lv_obj_t * lv_label_5 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_5, "—");
        lv_obj_set_x(lv_label_5, 113);
        lv_obj_set_y(lv_label_5, 23);
        lv_obj_add_style(lv_label_5, &section_style, 0);

        lv_obj_t * lv_obj_6 = lv_obj_create(lv_obj_4);
        lv_obj_set_x(lv_obj_6, 194);
        lv_obj_set_y(lv_obj_6, 14);
        lv_obj_set_width(lv_obj_6, 1);
        lv_obj_set_height(lv_obj_6, 26);
        lv_obj_set_style_bg_color(lv_obj_6, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_bg_opa(lv_obj_6, 255, 0);
        lv_obj_set_style_border_width(lv_obj_6, 0, 0);

        lv_obj_t * lv_label_6 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_6, "ROAST");
        lv_obj_set_x(lv_label_6, 205);
        lv_obj_set_y(lv_label_6, 10);
        lv_obj_set_style_text_font(lv_label_6, caption_font, 0);

        lv_obj_t * lv_label_7 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_7, "—");
        lv_obj_set_x(lv_label_7, 205);
        lv_obj_set_y(lv_label_7, 23);
        lv_obj_add_style(lv_label_7, &section_style, 0);

        lv_obj_t * lv_obj_7 = lv_obj_create(lv_obj_4);
        lv_obj_set_x(lv_obj_7, 286);
        lv_obj_set_y(lv_obj_7, 14);
        lv_obj_set_width(lv_obj_7, 1);
        lv_obj_set_height(lv_obj_7, 26);
        lv_obj_set_style_bg_color(lv_obj_7, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_bg_opa(lv_obj_7, 255, 0);
        lv_obj_set_style_border_width(lv_obj_7, 0, 0);

        lv_obj_t * lv_label_8 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_8, "CUP SIZE");
        lv_obj_set_x(lv_label_8, 296);
        lv_obj_set_y(lv_label_8, 10);
        lv_obj_set_style_text_font(lv_label_8, caption_font, 0);

        lv_obj_t * lv_label_9 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_9, "—");
        lv_obj_set_x(lv_label_9, 296);
        lv_obj_set_y(lv_label_9, 23);
        lv_obj_add_style(lv_label_9, &section_style, 0);

        lv_obj_t * lv_obj_8 = lv_obj_create(lv_obj_4);
        lv_obj_set_x(lv_obj_8, 377);
        lv_obj_set_y(lv_obj_8, 14);
        lv_obj_set_width(lv_obj_8, 1);
        lv_obj_set_height(lv_obj_8, 26);
        lv_obj_set_style_bg_color(lv_obj_8, lv_color_hex(0xbdceba), 0);
        lv_obj_set_style_bg_opa(lv_obj_8, 255, 0);
        lv_obj_set_style_border_width(lv_obj_8, 0, 0);

        lv_obj_t * lv_label_10 = lv_label_create(lv_obj_4);
        lv_label_set_text(lv_label_10, "STOCK");
        lv_obj_set_x(lv_label_10, 388);
        lv_obj_set_y(lv_label_10, 10);
        lv_obj_set_style_text_font(lv_label_10, caption_font, 0);

        lv_obj_t * stock = lv_label_create(lv_obj_4);
        lv_obj_set_name(stock, "stock");
        lv_label_set_text(stock, "—");
        lv_obj_set_x(stock, 388);
        lv_obj_set_y(stock, 23);
        lv_obj_set_width(stock, 70);
        lv_obj_set_height(stock, 25);
        lv_label_set_long_mode(stock, LV_LABEL_LONG_MODE_DOTS);
        lv_obj_add_style(stock, &section_style, 0);

        the_root = lv_obj_0;
    }
    #endif

    LV_TRACE_OBJ_CREATE("finished");

    return the_root;
}

/**********************
 *   STATIC FUNCTIONS
 **********************/

