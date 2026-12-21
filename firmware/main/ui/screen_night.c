/* Night: touched after dusk, a dim clock, the day's totals and when the screen wakes again. */
#include <stdio.h>

#include "screens.h"
#include "theme.h"

#define W 400 /* wider margins than by day */

/* "418 detections today, usually 390", with the number a step brighter. */
static void total(lv_obj_t *parent, int value, const char *what, int usual)
{
    char num[16], rest[64];
    lv_obj_t *spans = lv_spangroup_create(parent);
    lv_obj_set_size(spans, W, LV_SIZE_CONTENT);
    lv_obj_set_style_text_font(spans, BIRDY_FONT_SMALL, 0);
    lv_obj_set_style_text_line_space(spans, 5, 0);
    lv_obj_set_style_text_color(spans, birdy->ink_3, 0);
    lv_span_t *n = lv_spangroup_add_span(spans);
    lv_span_set_text(n, birdy_format_int(num, sizeof(num), value));
    lv_style_set_text_color(lv_span_get_style(n), birdy->ink_2);
    if (usual >= 0) {
        snprintf(rest, sizeof(rest), " %s, usually %d", what, usual);
    } else {
        snprintf(rest, sizeof(rest), " %s", what);
    }
    lv_span_set_text(lv_spangroup_add_span(spans), rest);
    lv_spangroup_refresh(spans);
}

lv_obj_t *screen_night_create(const birdy_night_t *night)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_hor(col, 40, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    birdy_text(col, BIRDY_TEXT_HERO, birdy->ink_2, night->now ? night->now : "");

    if (night->today) {
        lv_obj_t *totals = birdy_box(col, LV_FLEX_FLOW_COLUMN);
        lv_obj_set_style_margin_top(totals, 22, 0);
        total(totals, night->today->detections, "detections today", night->today->usual_detections);
        if (night->today->species >= 0) {
            total(totals, night->today->species, "species", night->today->usual_species);
        }
    }

    if (night->wake) {
        lv_obj_t *row = birdy_box(col, LV_FLEX_FLOW_ROW);
        lv_obj_set_width(row, W);
        lv_obj_set_flex_align(row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(row, 14, 0);
        lv_obj_set_style_margin_top(row, 36, 0);
        birdy_icon(row, BIRDY_ICON_MOON, 28, birdy->ink_3);
        char text[64];
        snprintf(text, sizeof(text), "Sleeping until the dawn chorus, about %s", night->wake);
        lv_obj_t *label = birdy_text(row, BIRDY_TEXT_CAPTION, birdy->ink_3, text);
        lv_obj_set_flex_grow(label, 1);
    }
    return scr;
}
