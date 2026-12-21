/* The AMOLED panel, its touch layer and LVGL.
 *
 * The board support package brings the panel up (bsp_display_new) and the touch controller
 * (bsp_touch_new); this file connects them to LVGL itself rather than through esp_lvgl_adapter,
 * because the adapter won't rotate a QSPI panel and the CO5300 can't swap X and Y. LVGL renders
 * the screen upright and the flush rotates each strip on its way to the panel. The panel is
 * square, so every rotation has the same 480 x 480 layout, and LVGL turns touch points to match.
 *
 * Call lv_lock() / lv_unlock() around any lv_ call made outside LVGL's own callbacks. */
#pragma once

#include "esp_err.h"
#include "lvgl.h"

/* Panel rotation that puts the screen upright with the USB-C port at the bottom. */
#define DISPLAY_ROTATION_USB_DOWN LV_DISPLAY_ROTATION_0

/* Start the panel, touch and the LVGL task, showing the screen at `rotation`. The panel stays
 * dark until display_set_brightness(). */
esp_err_t display_start(lv_display_rotation_t rotation);

/* Turn the screen to `rotation` (takes the LVGL lock). */
void display_set_rotation(lv_display_rotation_t rotation);
lv_display_rotation_t display_get_rotation(void);

/* Panel brightness, 0 to 100: the setting, which display_set_dim() leaves alone. */
void display_set_brightness(int percent);
int display_get_brightness(void);

/* Dim the panel below its brightness setting, from 255 (not at all) to 0 (dark), for changing
 * screens without redrawing: the panel's brightness changes at once, where a fade in LVGL would
 * redraw the whole screen for every step. */
void display_set_dim(uint8_t dim);
