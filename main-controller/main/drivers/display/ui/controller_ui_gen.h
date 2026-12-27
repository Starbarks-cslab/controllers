/**
 * @file controller_ui_gen.h
 */

#ifndef LVGL_PRO_CONTROLLER_UI_GEN_H
#define LVGL_PRO_CONTROLLER_UI_GEN_H

#ifndef UI_SUBJECT_STRING_LENGTH
#define UI_SUBJECT_STRING_LENGTH 256
#endif

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      INCLUDES
 *********************/

#ifdef LV_LVGL_H_INCLUDE_SIMPLE
    #include "lvgl.h"
#else
    #include "lvgl/lvgl.h"
#endif

#if defined(LV_USE_XML) && LV_USE_XML
    #include "lv_xml/lv_xml.h"
#endif



/* Prototypes for target functions, needed by responsive const definitions */

void controller_ui_set_target(uint32_t target);
uint32_t controller_ui_get_target(void);
bool controller_ui_check_target(uint32_t target);

/*********************
 *      DEFINES
 *********************/

#define CONTROLLER_UI_TARGET_UNDEFINED  (0 << 1)
#define CONTROLLER_UI_TARGET_ILI9488    (1 << 1)
#define CONTROLLER_UI_TARGET_ALL        0x0FFFFFFF

/* By default compile for all targets, allowing to switch to any targets at runtime */
#ifndef CONTROLLER_UI_COMPILE_TARGET
#define CONTROLLER_UI_COMPILE_TARGET CONTROLLER_UI_TARGET_ALL
#endif

#define CONTROLLER_UI_CHECK_COMPILE_TARGET(target) (CONTROLLER_UI_COMPILE_TARGET & (target) ? 1 : 0)

#ifndef LV_XML_EVAL_STRING_BUF_SIZE
    #define LV_XML_EVAL_STRING_BUF_SIZE 256
#endif

/**
 * Animation path of a style transition with a `bezier(…)` easing. The control
 * points come from the transition descriptor's `user_data`, as a transition
 * descriptor cannot store animation parameters itself.
 */
static inline int32_t controller_ui_style_transition_bezier_path_helper(const lv_anim_t * a)
{
    const lv_anim_bezier3_para_t * para = (const lv_anim_bezier3_para_t *)lv_anim_get_user_data(a);
    if(para == NULL) return lv_anim_path_linear(a);

    lv_anim_t a_tmp = *a;
    lv_anim_set_bezier3_param(&a_tmp, para->x1, para->y1, para->x2, para->y2);
    return lv_anim_path_custom_bezier3(&a_tmp);
}

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL VARIABLES
 **********************/

/*-------------------
 * Permanent screens
 *------------------*/

/*----------------
 * Global styles
 *----------------*/

extern lv_style_t screen_style;
extern lv_style_t panel_style;
extern lv_style_t header_style;
extern lv_style_t pill_style;
extern lv_style_t eyebrow_style;
extern lv_style_t title_style;
extern lv_style_t section_style;
extern lv_style_t body_style;
extern lv_style_t icon_tile_style;
extern lv_style_t footer_style;
extern lv_style_t progress_track;
extern lv_style_t progress_active;

/*----------------
 * Fonts
 *----------------*/

/* Targets: any */
extern lv_font_t * caption_font;
extern lv_font_t * label_font;
extern lv_font_t * body_font;
extern lv_font_t * name_font;
extern lv_font_t * section_font;
extern lv_font_t * heading_font;
extern lv_font_t * title_font;


/*----------------
 * Images
 *----------------*/

/* Targets: any */
extern const void * logo_boot;
extern const void * logo_header;
extern const void * badge_icon;
extern const void * warn_icon;
extern const void * load_icon;
extern const void * cross_icon;
extern const void * capsule_icon;
extern const void * capsule_small_icon;
extern const void * user_icon;
extern const void * selected_card_image;
extern const void * available_card;
extern const void * unavailable_card;
extern const void * unavailable_selected_card;

/*----------------
 * Subjects
 *----------------*/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/*----------------
 * Event Callbacks
 *----------------*/

/*----------------
 * Easing Callbacks
 *----------------*/

/**
 * Initialize the component library
 */

void controller_ui_init_gen(const char * asset_path);

/**********************
 *      MACROS
 **********************/

/**********************
 *   POST INCLUDES
 **********************/

/*Include all the widgets, components and screens of this library*/
#include "screens/admin_menu_gen.h"
#include "screens/booting_gen.h"
#include "screens/capsule_select_gen.h"
#include "screens/diagnosis_gen.h"
#include "screens/dispensing_gen.h"
#include "screens/loading_gen.h"
#include "screens/maintenance_gen.h"
#include "screens/refill_gen.h"
#include "screens/sign_in_gen.h"
#include "screens/system_fault_gen.h"

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LVGL_PRO_CONTROLLER_UI_GEN_H*/