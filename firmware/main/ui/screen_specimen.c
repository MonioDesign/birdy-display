#include <stdio.h>

#include "screens.h"
#include "theme.h"

#define SCREEN_W 480
#define MARGIN BIRDY_PX(16)
#define CONTENT_W (SCREEN_W - 2 * MARGIN)
#define HOURS 24

/* Made-up data in the shape of Birdy's /api/today, so the layout can be judged on the glass. */
static const char *SAMPLE_NAME = "Robin";
static const char *SAMPLE_STATUS = "resident";
static const char *SAMPLE_TIME = "10:38";
static const int SAMPLE_MINUTES_AGO = 4;
static const int SAMPLE_DETECTIONS = 212;
static const int SAMPLE_USUAL_BY_NOW = 180;
static const int SAMPLE_HOURS[HOURS] = {0, 0, 0, 0, 0, 2, 9, 31, 58, 64, 48};

static lv_obj_t *hour_strip(lv_obj_t *parent, const int *hours)
{
    int max = 0;
    for (int h = 0; h < HOURS; h++) {
        max = hours[h] > max ? hours[h] : max;
    }

    const int gap = BIRDY_PX(1);
    const int cell_w = (CONTENT_W - (HOURS - 1) * gap) / HOURS;
    lv_obj_t *strip = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_size(strip, CONTENT_W, BIRDY_PX(18));
    lv_obj_set_flex_align(strip, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    for (int h = 0; h < HOURS; h++) {
        const int step = birdy_seq_step(hours[h], max);
        lv_obj_t *cell = lv_obj_create(strip);
        lv_obj_remove_style_all(cell);
        lv_obj_set_size(cell, cell_w, LV_PCT(100));
        lv_obj_set_style_radius(cell, BIRDY_PX(1.5), 0);
        lv_obj_set_style_bg_color(cell, birdy->seq[step], 0);
        lv_obj_set_style_bg_opa(cell, LV_OPA_COVER, 0);
        if (step == 0) {
            /* "Nothing" must not look like "a little": a hairline edge. */
            lv_obj_set_style_border_color(cell, birdy->line, 0);
            lv_obj_set_style_border_width(cell, 1, 0);
        }
    }

    /* Hour labels under the first cell of each quarter of the day. */
    lv_obj_t *axis = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_layout(axis, LV_LAYOUT_NONE);
    lv_obj_set_size(axis, CONTENT_W, LV_SIZE_CONTENT);
    lv_obj_set_style_margin_top(axis, BIRDY_PX(4), 0);
    static const char *LABELS[] = {"00", "06", "12", "18"};
    for (int i = 0; i < 4; i++) {
        lv_obj_t *label = birdy_text(axis, BIRDY_TEXT_AXIS, birdy->ink_3, LABELS[i]);
        lv_obj_set_x(label, i * 6 * (CONTENT_W - cell_w) / (HOURS - 1));
    }
    return strip;
}

void screen_specimen_show(void)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, SCREEN_W, SCREEN_W);
    lv_obj_set_style_pad_hor(col, MARGIN, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    /* Just heard */
    lv_obj_t *top = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(top, CONTENT_W);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    birdy_text(top, BIRDY_TEXT_EYEBROW, birdy->ink_3, "JUST HEARD");
    birdy_text(top, BIRDY_TEXT_EYEBROW, birdy->ink_3, "SAMPLE DATA");

    lv_obj_t *name = birdy_text(col, BIRDY_TEXT_DISPLAY, birdy->ink, SAMPLE_NAME);
    lv_obj_set_width(name, CONTENT_W);
    lv_obj_set_style_margin_top(name, BIRDY_PX(4), 0);

    lv_obj_t *meta = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(meta, CONTENT_W);
    lv_obj_set_flex_align(meta, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_margin_top(meta, BIRDY_PX(4), 0);
    char when[32];
    snprintf(when, sizeof(when), "%s · %d min ago", SAMPLE_TIME, SAMPLE_MINUTES_AGO);
    birdy_text(meta, BIRDY_TEXT_BODY, birdy->ink_2, when);
    birdy_status_chip(meta, SAMPLE_STATUS);

    lv_obj_t *rule = lv_obj_create(col);
    lv_obj_remove_style_all(rule);
    lv_obj_set_size(rule, CONTENT_W, 2);
    lv_obj_set_style_bg_color(rule, birdy->line, 0);
    lv_obj_set_style_bg_opa(rule, LV_OPA_COVER, 0);
    lv_obj_set_style_margin_ver(rule, BIRDY_PX(12), 0);

    /* Today so far: the number, its baseline, and the hours. */
    birdy_text(col, BIRDY_TEXT_EYEBROW, birdy->ink_3, "TODAY SO FAR");

    lv_obj_t *figure_row = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(figure_row, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(figure_row, BIRDY_PX(8), 0);
    lv_obj_set_style_margin_top(figure_row, BIRDY_PX(4), 0);
    char figure[12];
    snprintf(figure, sizeof(figure), "%d", SAMPLE_DETECTIONS);
    birdy_text(figure_row, BIRDY_TEXT_FIGURE, birdy->accent, figure);
    lv_obj_t *words = birdy_box(figure_row, LV_FLEX_FLOW_COLUMN);
    birdy_text(words, BIRDY_TEXT_BODY, birdy->ink, "detections");
    char usual[40];
    snprintf(usual, sizeof(usual), "usually %d by now", SAMPLE_USUAL_BY_NOW);
    birdy_text(words, BIRDY_TEXT_SMALL, birdy->ink_3, usual);

    lv_obj_t *strip = hour_strip(col, SAMPLE_HOURS);
    lv_obj_set_style_margin_top(strip, BIRDY_PX(8), 0);

    lv_screen_load(scr);
}
