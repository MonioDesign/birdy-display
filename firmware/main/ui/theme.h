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
    BIRDY_TEXT_HERO, /* numbers only: digits , . : + % K × – − */
    BIRDY_TEXT_DISPLAY,
    BIRDY_TEXT_SECTION,
    BIRDY_TEXT_TAKEAWAY,
    BIRDY_TEXT_FIGURE,
    BIRDY_TEXT_TITLE,
    BIRDY_TEXT_STAT,
    BIRDY_TEXT_BODY,
    BIRDY_TEXT_SMALL,
    BIRDY_TEXT_CHIP,
    BIRDY_TEXT_CAPTION,
    BIRDY_TEXT_AXIS,
    BIRDY_TEXT_EYEBROW,
} birdy_text_role_t;

/* A label in a type role: its font, line height and letter spacing. Eyebrow text is passed in
 * upper case (LVGL has no text-transform). */
lv_obj_t *birdy_text(lv_obj_t *parent, birdy_text_role_t role, lv_color_t color, const char *text);

/* A label in the first of `roles` that fits `text` on one line in `max_w`; if none does, the last
 * role, wrapped to `max_w`. For names, which run from "Wren" to "Lesser Spotted Woodpecker". */
lv_obj_t *birdy_text_fit(lv_obj_t *parent, const birdy_text_role_t *roles, int n_roles, lv_color_t color,
                         const char *text, int32_t max_w);

/* A screen in Birdy's page colour, with nothing scrolling. */
lv_obj_t *birdy_screen_create(void);

/* A plain layout box: no background, border, padding or scrolling. */
lv_obj_t *birdy_box(lv_obj_t *parent, lv_flex_flow_t flow);

/* A pill with a word in it, as Birdy's .trail-chip: `bg` behind `fg` text. */
lv_obj_t *birdy_chip(lv_obj_t *parent, lv_color_t bg, lv_color_t fg, const char *text);

/* Seasonal status chip: a dot and the word on sunken, pill-shaped. `status` is a key from Birdy's
 * /api/phenology (resident, summer_visitor, winter_visitor, passage_migrant, irregular,
 * occasional); anything else is shown as occasional, as Birdy does. NULL gives no chip (NULL). */
lv_obj_t *birdy_status_chip(lv_obj_t *parent, const char *status);

/* Recolour a chip from birdy_chip() or birdy_status_chip(), for one that sits on a photo. */
void birdy_chip_set_colors(lv_obj_t *chip, lv_color_t bg, lv_opa_t bg_opa, lv_color_t fg);

/* Small drawn icons, `size` pixels square. */
typedef enum {
    BIRDY_ICON_PLAY,     /* a triangle pointing right */
    BIRDY_ICON_STOP,     /* a square with softened corners */
    BIRDY_ICON_MINUS,    /* a bar */
    BIRDY_ICON_PLUS,     /* two bars, crossed */
    BIRDY_ICON_OFFLINE,  /* Wi-Fi arcs, struck through */
    BIRDY_ICON_MOON,     /* a crescent, for night */
} birdy_icon_t;
lv_obj_t *birdy_icon(lv_obj_t *parent, birdy_icon_t icon, int32_t size, lv_color_t color);

/* A whole number as Birdy writes it, with thousands separated: 1482 -> "1,482". */
const char *birdy_format_int(char *buf, size_t len, int n);

/* A bird's name without the "Eurasian", "European", "Common" or "Northern" that BirdNET puts in
 * front, as Birdy's shortName(): "European Robin" -> "Robin". Points into `name`. */
const char *birdy_short_name(const char *name);

/* The step on the seq ramp for a value: square-root steps, 0 only for nothing (DESIGN_SYSTEM.md). */
int birdy_seq_step(int value, int max);
