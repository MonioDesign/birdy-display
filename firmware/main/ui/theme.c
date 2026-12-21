#include "theme.h"

#include <math.h>
#include <string.h>

const birdy_palette_t *birdy = &birdy_palette_dark;

typedef struct {
    const lv_font_t *font;
    uint8_t css_px;        /* size in Birdy's CSS pixels */
    uint8_t line_height;   /* CSS line-height x 100 */
    int8_t tracking;       /* CSS letter-spacing in em x 1000 */
} role_t;

/* Sizes, line heights and tracking from Birdy's frontend/src/styles/base.css. */
static const role_t ROLES[] = {
    [BIRDY_TEXT_DISPLAY] = {BIRDY_FONT_DISPLAY, 30, 115, -10},
    [BIRDY_TEXT_SECTION] = {BIRDY_FONT_SECTION, 24, 120, -10},
    [BIRDY_TEXT_TAKEAWAY] = {BIRDY_FONT_TAKEAWAY, 21, 128, 0},
    [BIRDY_TEXT_FIGURE] = {BIRDY_FONT_FIGURE, 40, 100, -10},
    [BIRDY_TEXT_TITLE] = {BIRDY_FONT_TITLE, 17, 130, 0},
    [BIRDY_TEXT_STAT] = {BIRDY_FONT_STAT, 24, 115, 0},
    [BIRDY_TEXT_BODY] = {BIRDY_FONT_BODY, 15, 150, 0},
    [BIRDY_TEXT_SMALL] = {BIRDY_FONT_SMALL, 13, 145, 0},
    [BIRDY_TEXT_CAPTION] = {BIRDY_FONT_CAPTION, 12, 140, 0},
    [BIRDY_TEXT_AXIS] = {BIRDY_FONT_AXIS, 11, 130, 0},
    [BIRDY_TEXT_EYEBROW] = {BIRDY_FONT_EYEBROW, 11, 130, 90},
};

lv_obj_t *birdy_text(lv_obj_t *parent, birdy_text_role_t role, lv_color_t color, const char *text)
{
    const role_t *r = &ROLES[role];
    const int px = BIRDY_PX(r->css_px);
    lv_obj_t *label = lv_label_create(parent);
    lv_label_set_text(label, text);
    lv_obj_set_style_text_font(label, r->font, 0);
    lv_obj_set_style_text_color(label, color, 0);
    /* LVGL's line_space is added to the font's own line height; make the total the role's. */
    lv_obj_set_style_text_line_space(label, (px * r->line_height + 50) / 100 - lv_font_get_line_height(r->font), 0);
    lv_obj_set_style_text_letter_space(label, (px * r->tracking + (r->tracking < 0 ? -500 : 500)) / 1000, 0);
    return label;
}

lv_obj_t *birdy_screen_create(void)
{
    lv_obj_t *scr = lv_obj_create(NULL);
    lv_obj_set_scrollable(scr, false);
    lv_obj_set_style_bg_color(scr, birdy->page, 0);
    lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
    return scr;
}

lv_obj_t *birdy_box(lv_obj_t *parent, lv_flex_flow_t flow)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_set_scrollable(box, false);
    lv_obj_set_size(box, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_flex_flow(box, flow);
    return box;
}

typedef struct {
    const char *key;
    const char *label;
    bool ring;  /* hollow ring rather than a filled dot */
} status_t;

/* As Birdy's frontend/src/components/ui/StatusChip.jsx. */
static const status_t STATUSES[] = {
    {"resident", "Resident", false},
    {"summer_visitor", "Summer visitor", false},
    {"winter_visitor", "Winter visitor", false},
    {"passage_migrant", "Passage migrant", false},
    {"irregular", "Part-year", true},
    {"occasional", "Occasional", true},
};

static lv_color_t status_colour(const char *key)
{
    if (strcmp(key, "resident") == 0) return birdy->status_resident;
    if (strcmp(key, "summer_visitor") == 0) return birdy->status_summer;
    if (strcmp(key, "winter_visitor") == 0) return birdy->status_winter;
    if (strcmp(key, "passage_migrant") == 0) return birdy->status_passage;
    return birdy->status_other;
}

lv_obj_t *birdy_status_chip(lv_obj_t *parent, const char *status)
{
    const status_t *s = &STATUSES[5];
    for (size_t i = 0; status && i < sizeof(STATUSES) / sizeof(STATUSES[0]); i++) {
        if (strcmp(status, STATUSES[i].key) == 0) {
            s = &STATUSES[i];
        }
    }

    lv_obj_t *chip = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(chip, birdy->sunken, 0);
    lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(chip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_hor(chip, BIRDY_PX(10), 0);
    lv_obj_set_style_pad_ver(chip, BIRDY_PX(2), 0);
    lv_obj_set_style_pad_column(chip, BIRDY_PX(6), 0);

    lv_obj_t *dot = lv_obj_create(chip);
    lv_obj_remove_style_all(dot);
    lv_obj_set_size(dot, BIRDY_PX(8), BIRDY_PX(8));
    lv_obj_set_style_radius(dot, LV_RADIUS_CIRCLE, 0);
    if (s->ring) {
        lv_obj_set_style_border_color(dot, status_colour(s->key), 0);
        lv_obj_set_style_border_width(dot, 3, 0);
    } else {
        lv_obj_set_style_bg_color(dot, status_colour(s->key), 0);
        lv_obj_set_style_bg_opa(dot, LV_OPA_COVER, 0);
    }

    birdy_text(chip, BIRDY_TEXT_CAPTION, birdy->ink_2, s->label);
    return chip;
}

int birdy_seq_step(int value, int max)
{
    if (value <= 0 || max <= 0) {
        return 0;
    }
    int step = (int)ceilf(sqrtf((float)value / (float)max) * (BIRDY_SEQ_STEPS - 1));
    return step < 1 ? 1 : (step > BIRDY_SEQ_STEPS - 1 ? BIRDY_SEQ_STEPS - 1 : step);
}
