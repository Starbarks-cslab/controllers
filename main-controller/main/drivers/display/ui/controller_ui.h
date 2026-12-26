/**
 * @file controller_ui.h
 */

#ifndef LVGL_PRO_CONTROLLER_UI_H
#define LVGL_PRO_CONTROLLER_UI_H

#ifdef __cplusplus
extern "C" {
#endif

/*********************
 *      DEFINES
 *********************/

/* Target(s) selected at startup: one or more CONTROLLER_UI_TARGET_* values OR-ed together. */
#ifndef CONTROLLER_UI_COMPILE_TARGET
#define CONTROLLER_UI_COMPILE_TARGET CONTROLLER_UI_TARGET_ALL
#endif

/*********************
 *      INCLUDES
 *********************/

#include "controller_ui_gen.h"

/**********************
 *      TYPEDEFS
 **********************/

/**********************
 * GLOBAL VARIABLES
 **********************/

/**********************
 * GLOBAL PROTOTYPES
 **********************/

/**
 * Initialize the component library
 */
void controller_ui_init(const char * asset_path);

/**********************
 *      MACROS
 **********************/

#ifdef __cplusplus
} /*extern "C"*/
#endif

#endif /*LVGL_PRO_CONTROLLER_UI_H*/