/* Today: the finding first ("Busier than usual"), then detections and species against a usual day
 * by now, and the day so far hour by hour on the seq ramp. */
#include <stdio.h>

#include "screens.h"
#include "theme.h"

#define W 416 /* 480 less the margins */
#define USUAL_BAND 0.15f /* as Birdy's overview/model.js: a change smaller than this is "about usual" */

static const char *verdict(const birdy_today_t *t)
{
    if (t->usual_detections <= 0) {
        return "So far today";
    }
    const float r = (float)t->detections / (float)t->usual_detections - 1.0f;
    return r > USUAL_BAND ? "Busier than usual" : r < -USUAL_BAND ? "Quieter than usual" : "About a usual day";
}

static void figure(lv_obj_t *parent, int value, const char *what, int usual)
{
    lv_obj_t *box = birdy_box(parent, LV_FLEX_FLOW_COLUMN);
    char buf[48], num[16];
    birdy_text(box, BIRDY_TEXT_FIGURE, birdy->accent, birdy_format_int(num, sizeof(num), value));
    lv_obj_t *label = birdy_text(box, BIRDY_TEXT_SMALL, birdy->ink_2, what);
    lv_obj_set_style_margin_top(label, 8, 0);
    if (usual >= 0) {
        /* "by now" is in the heading (TODAY SO FAR, 13:18), as on Top five: short enough for 12,345 */
        snprintf(buf, sizeof(buf), "usually %s", birdy_format_int(num, sizeof(num), usual));
        birdy_text(box, BIRDY_TEXT_CAPTION, birdy->ink_3, buf);
    }
}

static void hour_strip(lv_obj_t *parent, const int *hours)
{
    int max = 0;
    for (int h = 0; h < BIRDY_HOURS; h++) {
        max = hours[h] > max ? hours[h] : max;
    }

    const int gap = 3;
    lv_obj_t *strip = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(strip, W, 40);
    lv_obj_set_style_pad_column(strip, gap, 0);
    lv_obj_set_style_margin_top(strip, 24, 0);
    for (int h = 0; h < BIRDY_HOURS; h++) {
        lv_obj_t *cell = lv_obj_create(strip);
        lv_obj_remove_style_all(cell);
        lv_obj_set_flex_grow(cell, 1);
        lv_obj_set_height(cell, LV_PCT(100));
        lv_obj_set_style_radius(cell, 4, 0);
        if (hours[h] < 0) {
            /* Still to come: an outline only. */
            lv_obj_set_style_border_color(cell, birdy->line, 0);
            lv_obj_set_style_border_width(cell, 1, 0);
            continue;
        }
        const int step = birdy_seq_step(hours[h], max);
        lv_obj_set_style_bg_color(cell, birdy->seq[step], 0);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
        if (step == 0) {
            /* "Nothing" must not look like "a little": a hairline edge. */
            lv_obj_set_style_border_color(cell, birdy->line, 0);
            lv_obj_set_style_border_width(cell, 1, 0);
        }
    }

    /* Hours under the start of each quarter of the day. */
    lv_obj_t *axis = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(axis, W);
    lv_obj_set_style_margin_top(axis, 8, 0);
    static const char *LABELS[] = {"00", "06", "12", "18"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *label = birdy_text(axis, BIRDY_TEXT_AXIS, birdy->ink_3, LABELS[i]);
        lv_obj_set_flex_grow(label, 1);
    }
}

lv_obj_t *screen_today_create(const birdy_today_t *today)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_all(col, 32, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *head = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(head, W);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    birdy_text(head, BIRDY_TEXT_EYEBROW, birdy->ink_3, "TODAY SO FAR");
    if (today->now) {
        birdy_text(head, BIRDY_TEXT_EYEBROW, birdy->ink_3, today->now);
    }

    lv_obj_t *title = birdy_text(col, BIRDY_TEXT_TAKEAWAY, birdy->ink, verdict(today));
    lv_obj_set_width(title, W);
    lv_obj_set_style_margin_top(title, 8, 0);

    /* The two numbers, each with its baseline. The second column is as wide as it needs. */
    lv_obj_t *figures = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(figures, W);
    lv_obj_set_style_margin_top(figures, 22, 0);
    lv_obj_set_style_pad_column(figures, 24, 0);
    figure(figures, today->detections, "detections", today->usual_detections);
    if (today->species >= 0) {
        figure(figures, today->species, "species", today->usual_species);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(figures); i++) {
        lv_obj_set_flex_grow(lv_obj_get_child(figures, i), 1); /* two equal columns */
    }

    hour_strip(col, today->hours);
    return scr;
}
