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

lv_font_t * caption_font;
extern lv_font_t caption_font_data;
lv_font_t * label_font;
extern lv_font_t label_font_data;
lv_font_t * body_font;
extern lv_font_t body_font_data;
lv_font_t * name_font;
extern lv_font_t name_font_data;
lv_font_t * section_font;
extern lv_font_t section_font_data;
lv_font_t * heading_font;
extern lv_font_t heading_font_data;
lv_font_t * title_font;
extern lv_font_t title_font_data;

/*----------------
 * Images
 *----------------*/

/* Targets: any */
const void * logo_boot = NULL;
extern const void * logo_boot_data;
const void * logo_header = NULL;
extern const void * logo_header_data;
const void * badge_icon = NULL;
extern const void * badge_icon_data;
const void * warn_icon = NULL;
extern const void * warn_icon_data;
const void * load_icon = NULL;
extern const void * load_icon_data;
const void * cross_icon = NULL;
extern const void * cross_icon_data;
const void * capsule_icon = NULL;
extern const void * capsule_icon_data;
const void * capsule_small_icon = NULL;
extern const void * capsule_small_icon_data;
const void * user_icon = NULL;
extern const void * user_icon_data;
const void * selected_card_image = NULL;
extern const void * selected_card_image_data;
const void * available_card = NULL;
extern const void * available_card_data;
const void * unavailable_card = NULL;
extern const void * unavailable_card_data;
const void * unavailable_selected_card = NULL;
extern const void * unavailable_selected_card_data;

/*----------------
 * Global styles
 *----------------*/

lv_style_t screen_style;
lv_style_t panel_style;
lv_style_t header_style;
lv_style_t pill_style;
lv_style_t eyebrow_style;
lv_style_t title_style;
lv_style_t section_style;
lv_style_t body_style;
lv_style_t icon_tile_style;
lv_style_t footer_style;
lv_style_t progress_track;
lv_style_t progress_active;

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

    /* Targets: any */

    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        if (!caption_font) {
            /* caption_font */
            /* get font 'caption_font' from a C array */
            caption_font = &caption_font_data;

        }
        if (!label_font) {
            /* label_font */
            /* get font 'label_font' from a C array */
            label_font = &label_font_data;

        }
        if (!body_font) {
            /* body_font */
            /* get font 'body_font' from a C array */
            body_font = &body_font_data;

        }
        if (!name_font) {
            /* name_font */
            /* get font 'name_font' from a C array */
            name_font = &name_font_data;

        }
        if (!section_font) {
            /* section_font */
            /* get font 'section_font' from a C array */
            section_font = &section_font_data;

        }
        if (!heading_font) {
            /* heading_font */
            /* get font 'heading_font' from a C array */
            heading_font = &heading_font_data;

        }
        if (!title_font) {
            /* title_font */
            /* get font 'title_font' from a C array */
            title_font = &title_font_data;

        }
    }
    #endif

    /*----------------
     * Images
     *----------------*/

    /* Targets: any */
    #if CONTROLLER_UI_CHECK_COMPILE_TARGET(CONTROLLER_UI_TARGET_ALL)
    if (controller_ui_check_target(CONTROLLER_UI_TARGET_ALL)) {
        /* logo_boot */
        if (!logo_boot) {
            logo_boot = &logo_boot_data;
        }
        /* logo_header */
        if (!logo_header) {
            logo_header = &logo_header_data;
        }
        /* badge_icon */
        if (!badge_icon) {
            badge_icon = &badge_icon_data;
        }
        /* warn_icon */
        if (!warn_icon) {
            warn_icon = &warn_icon_data;
        }
        /* load_icon */
        if (!load_icon) {
            load_icon = &load_icon_data;
        }
        /* cross_icon */
        if (!cross_icon) {
            cross_icon = &cross_icon_data;
        }
        /* capsule_icon */
        if (!capsule_icon) {
            capsule_icon = &capsule_icon_data;
        }
        /* capsule_small_icon */
        if (!capsule_small_icon) {
            capsule_small_icon = &capsule_small_icon_data;
        }
        /* user_icon */
        if (!user_icon) {
            user_icon = &user_icon_data;
        }
        /* selected_card_image */
        if (!selected_card_image) {
            selected_card_image = &selected_card_image_data;
        }
        /* available_card */
        if (!available_card) {
            available_card = &available_card_data;
        }
        /* unavailable_card */
        if (!unavailable_card) {
            unavailable_card = &unavailable_card_data;
        }
        /* unavailable_selected_card */
        if (!unavailable_selected_card) {
            unavailable_selected_card = &unavailable_selected_card_data;
        }
    }
    #endif

    /*----------------
     * Global styles
     *----------------*/

    static bool style_inited = false;

    if (!style_inited) {
        /*Init all styles*/
        lv_style_init(&screen_style);
        lv_style_init(&panel_style);
        lv_style_init(&header_style);
        lv_style_init(&pill_style);
        lv_style_init(&eyebrow_style);
        lv_style_init(&title_style);
        lv_style_init(&section_style);
        lv_style_init(&body_style);
        lv_style_init(&icon_tile_style);
        lv_style_init(&footer_style);
        lv_style_init(&progress_track);
        lv_style_init(&progress_active);

        lv_style_set_bg_color(&screen_style, lv_color_hex(0xf7f1de));
        lv_style_set_bg_opa(&screen_style, 255);
        lv_style_set_text_color(&screen_style, lv_color_hex(0x073e2d));
        lv_style_set_text_font(&screen_style, body_font);
        lv_style_set_pad_all(&screen_style, 0);
        lv_style_set_border_width(&screen_style, 0);
        lv_style_set_radius(&screen_style, 0);
        lv_style_set_pad_all(&panel_style, 0);
        lv_style_set_border_width(&panel_style, 0);
        lv_style_set_radius(&panel_style, 0);
        lv_style_set_bg_opa(&panel_style, 0);
        lv_style_set_bg_color(&header_style, lv_color_hex(0x073e2d));
        lv_style_set_bg_opa(&header_style, 255);
        lv_style_set_text_color(&header_style, lv_color_hex(0xf7f1de));
        lv_style_set_bg_color(&pill_style, lv_color_hex(0x245741));
        lv_style_set_bg_opa(&pill_style, 255);
        lv_style_set_radius(&pill_style, 24);
        lv_style_set_text_font(&pill_style, label_font);
        lv_style_set_text_color(&pill_style, lv_color_hex(0xf7f1de));
        lv_style_set_text_color(&eyebrow_style, lv_color_hex(0x50675b));
        lv_style_set_text_font(&eyebrow_style, label_font);
        lv_style_set_text_color(&title_style, lv_color_hex(0x073e2d));
        lv_style_set_text_font(&title_style, title_font);
        lv_style_set_text_color(&section_style, lv_color_hex(0x073e2d));
        lv_style_set_text_font(&section_style, section_font);
        lv_style_set_text_color(&body_style, lv_color_hex(0x50675b));
        lv_style_set_text_font(&body_style, body_font);
        lv_style_set_bg_color(&icon_tile_style, lv_color_hex(0xd5e6cf));
        lv_style_set_bg_opa(&icon_tile_style, 255);
        lv_style_set_border_color(&icon_tile_style, lv_color_hex(0xddbe65));
        lv_style_set_border_width(&icon_tile_style, 2);
        lv_style_set_radius(&icon_tile_style, 22);
        lv_style_set_bg_opa(&footer_style, 0);
        lv_style_set_border_side(&footer_style, LV_BORDER_SIDE_TOP);
        lv_style_set_border_width(&footer_style, 1);
        lv_style_set_border_color(&footer_style, lv_color_hex(0xbdceba));
        lv_style_set_text_color(&footer_style, lv_color_hex(0x50675b));
        lv_style_set_text_font(&footer_style, label_font);
        lv_style_set_bg_color(&progress_track, lv_color_hex(0xd8e0cf));
        lv_style_set_bg_opa(&progress_track, 255);
        lv_style_set_border_width(&progress_track, 0);
        lv_style_set_radius(&progress_track, 4);
        lv_style_set_pad_all(&progress_track, 0);
        lv_style_set_bg_color(&progress_active, lv_color_hex(0x238a53));
        lv_style_set_bg_opa(&progress_active, 255);
        lv_style_set_radius(&progress_active, 4);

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

    /* Check all fonts / default if needed. This prevents fonts that are used in one target but
       defined in another from causing assertion failures during rendering of the Preview. */
    check_font(&caption_font, "caption_font");
    check_font(&label_font, "label_font");
    check_font(&body_font, "body_font");
    check_font(&name_font, "name_font");
    check_font(&section_font, "section_font");
    check_font(&heading_font, "heading_font");
    check_font(&title_font, "title_font");

    /* Register fonts */
    lv_xml_register_font(NULL, "caption_font", caption_font);
    lv_xml_register_font(NULL, "label_font", label_font);
    lv_xml_register_font(NULL, "body_font", body_font);
    lv_xml_register_font(NULL, "name_font", name_font);
    lv_xml_register_font(NULL, "section_font", section_font);
    lv_xml_register_font(NULL, "heading_font", heading_font);
    lv_xml_register_font(NULL, "title_font", title_font);

    /* Register subjects */

    /* Register callbacks */

    /* Register easing callbacks */

    /* Register images */
    lv_xml_register_image(NULL, "logo_boot", logo_boot);
    lv_xml_register_image(NULL, "logo_header", logo_header);
    lv_xml_register_image(NULL, "badge_icon", badge_icon);
    lv_xml_register_image(NULL, "warn_icon", warn_icon);
    lv_xml_register_image(NULL, "load_icon", load_icon);
    lv_xml_register_image(NULL, "cross_icon", cross_icon);
    lv_xml_register_image(NULL, "capsule_icon", capsule_icon);
    lv_xml_register_image(NULL, "capsule_small_icon", capsule_small_icon);
    lv_xml_register_image(NULL, "user_icon", user_icon);
    lv_xml_register_image(NULL, "selected_card_image", selected_card_image);
    lv_xml_register_image(NULL, "available_card", available_card);
    lv_xml_register_image(NULL, "unavailable_card", unavailable_card);
    lv_xml_register_image(NULL, "unavailable_selected_card", unavailable_selected_card);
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