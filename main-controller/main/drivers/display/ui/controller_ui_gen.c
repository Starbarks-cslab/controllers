/**
 * @file controller_ui_gen.c
 */

/*********************
 *      INCLUDES
 *********************/

#include "controller_ui.h"

#if defined(LV_USE_XML) && LV_USE_XML
#endif /* LV_USE_XML */

/*********************
 *      DEFINES
 *********************/

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 *  STATIC PROTOTYPES
 **********************/

static void check_font(lv_font_t ** font, const char * name);

/**********************
 *  STATIC VARIABLES
 **********************/

static uint32_t controller_ui_target = CONTROLLER_UI_COMPILE_TARGET;

/*----------------
 * Translations
 *----------------*/

/**********************
 *  GLOBAL VARIABLES
 **********************/

/*--------------------
 *  Permanent screens
 *-------------------*/

/*----------------
 * Fonts
 *----------------*/



/*----------------
 * Images
 *----------------*/



/*----------------
 * Global styles
 *----------------*/

lv_style_t screen_style;
lv_style_t title_style;

/*----------------
 * Subjects
 *----------------*/

/**********************
 *      MACROS
 **********************/

/**********************
 *   GLOBAL FUNCTIONS
 **********************/

void controller_ui_init_gen(const char * asset_path)
{

    /*----------------
     * Fonts
     *----------------*/



    /*----------------
     * Images
     *----------------*/



    /*----------------
     * Global styles
     *----------------*/

    static bool style_inited = false;

    if (!style_inited) {
        /*Init all styles*/
        lv_style_init(&screen_style);
        lv_style_init(&title_style);

        lv_style_set_bg_color(&screen_style, lv_color_hex(0x101820));
        lv_style_set_text_color(&screen_style, lv_color_hex(0xf2f5f7));
        lv_style_set_pad_all(&screen_style, 16);
        lv_style_set_pad_row(&screen_style, 16);
        lv_style_set_text_color(&title_style, lv_color_hex(0x73daca));

        style_inited = true;
    }

    /*----------------
     * Subjects
     *----------------*/
    /*----------------
     * Translations
     *----------------*/

#if defined(LV_USE_XML) && LV_USE_XML
    /* Register widgets */


    /* Register fonts */

    /* Register subjects */

    /* Register callbacks */

    /* Register easing callbacks */

    /* Register images */
#endif

#if !defined(LV_USE_XML) || LV_USE_XML == 0
    /*--------------------
     *  Permanent screens
     *-------------------*/
    /* If XML is enabled it's assumed that the permanent screens are created
     * manually from XML using lv_xml_create() */
#endif
}

void controller_ui_set_target(uint32_t target)
{
    controller_ui_target = target;
}

uint32_t controller_ui_get_target(void)
{
    return controller_ui_target;
}

bool controller_ui_check_target(uint32_t target)
{
    return (controller_ui_target & target) ? true : false;
}

/* Callbacks */

/**********************
 *   STATIC FUNCTIONS
 **********************/

static void check_font(lv_font_t ** font, const char * name)
{
    if (!(*font)) {
        *font = (lv_font_t *)LV_FONT_DEFAULT;
        LV_LOG_WARN("font `%s` was not set. Using `LV_FONT_DEFAULT` instead", name);
    }
}