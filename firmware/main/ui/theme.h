/* Birdy's look on the device: the palette, the type roles and the few shared components.
 * Colours come only from generated/birdy_tokens.h and fonts only from generated/birdy_fonts.h.
 * Every lv_ call here needs the LVGL lock (lv_lock), as anywhere else. */
#pragma once

#include "lvgl.h"
#include "birdy_tokens.h"
#include "birdy_fonts.h"

/* Device pixels per Birdy CSS pixel (the fonts are generated at the same scale: tools/gen_fonts.py). */
#define BIRDY_SCALE 2
#define BIRDY_PX(css_px) ((css_px) * BIRDY_SCALE)

/* The palette in use. The AMOLED prefers the dark theme. */
extern const birdy_palette_t *birdy;

/* Birdy's type roles (docs/DESIGN_SYSTEM.md, section 3). */
typedef enum {
    BIRDY_TEXT_DISPLAY,
    BIRDY_TEXT_SECTION,
    BIRDY_TEXT_TAKEAWAY,
    BIRDY_TEXT_FIGURE,
    BIRDY_TEXT_TITLE,
    BIRDY_TEXT_STAT,
    BIRDY_TEXT_BODY,
    BIRDY_TEXT_SMALL,
    BIRDY_TEXT_CAPTION,
    BIRDY_TEXT_AXIS,
    BIRDY_TEXT_EYEBROW,
} birdy_text_role_t;

/* A label in a type role: its font, line height and letter spacing. Eyebrow text is passed in
 * upper case (LVGL has no text-transform). */
lv_obj_t *birdy_text(lv_obj_t *parent, birdy_text_role_t role, lv_color_t color, const char *text);

/* A screen in Birdy's page colour, with nothing scrolling. */
lv_obj_t *birdy_screen_create(void);

/* A plain layout box: no background, border, padding or scrolling. */
lv_obj_t *birdy_box(lv_obj_t *parent, lv_flex_flow_t flow);

/* Seasonal status chip: a dot and the word on sunken, pill-shaped. `status` is a key from Birdy's
 * /api/phenology (resident, summer_visitor, winter_visitor, passage_migrant, irregular,
 * occasional); anything else is shown as occasional, as Birdy does. */
lv_obj_t *birdy_status_chip(lv_obj_t *parent, const char *status);

/* The step on the seq ramp for a value: square-root steps, 0 only for nothing (DESIGN_SYSTEM.md). */
int birdy_seq_step(int value, int max);
