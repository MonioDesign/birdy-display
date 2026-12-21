/* Top five so far: each bird's count today as a bar, with a tick where it usually is by now. */
#include <stdio.h>

#include "screens.h"
#include "theme.h"

#define W 416
#define AVATAR 56
#define BAR_H 10
#define TICK_W 4
#define TICK_H 20

static void legend_bar(lv_obj_t *parent, int32_t w, int32_t h, int32_t radius, lv_color_t color)
{
    lv_obj_t *mark = lv_obj_create(parent);
    lv_obj_remove_style_all(mark);
    lv_obj_set_size(mark, w, h);
    lv_obj_set_style_radius(mark, radius, 0);
    lv_obj_set_style_bg_color(mark, color, 0);
    lv_obj_set_style_bg_opa(mark, LV_OPA_COVER, 0);
}

static void row(lv_obj_t *parent, const birdy_top_t *bird, int max)
{
    lv_obj_t *r = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(r, W);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(r, 16, 0);
    photo_create(r, &bird->photo, AVATAR, AVATAR, LV_RADIUS_CIRCLE);

    const int32_t right_w = W - AVATAR - 16;
    lv_obj_t *right = birdy_box(r, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(right, right_w);

    /* Name on the left; the count and its usual on the right. */
    lv_obj_t *line = birdy_box(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(line, right_w);
    lv_obj_set_flex_align(line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
    lv_obj_set_style_pad_column(line, 8, 0);
    char num[16], usual[32];
    lv_obj_t *count = birdy_text(line, BIRDY_TEXT_CHIP, birdy->ink, birdy_format_int(num, sizeof(num), bird->today));
    lv_obj_set_style_margin_bottom(count, 2, 0);
    int32_t numbers_w = lv_obj_get_style_pad_column(line, 0);
    lv_obj_update_layout(count);
    numbers_w += lv_obj_get_width(count);
    if (bird->usual_by_now >= 0) {
        snprintf(usual, sizeof(usual), "usually %s", birdy_format_int(num, sizeof(num), bird->usual_by_now));
        lv_obj_t *u = birdy_text(line, BIRDY_TEXT_AXIS, birdy->ink_3, usual);
        lv_obj_set_style_margin_bottom(u, 4, 0);
        lv_obj_update_layout(u);
        numbers_w += lv_obj_get_style_pad_column(line, 0) + lv_obj_get_width(u);
    }
    /* The name in what's left, on one line: smaller when it's long ("Long-tailed Tit") */
    static const birdy_text_role_t NAME_ROLES[] = {BIRDY_TEXT_TITLE, BIRDY_TEXT_BODY, BIRDY_TEXT_SMALL};
    lv_obj_t *name = birdy_text_fit(line, NAME_ROLES, 3, birdy->ink, birdy_short_name(bird->common_name),
                                    right_w - numbers_w);
    lv_label_set_long_mode(name, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(name, lv_font_get_line_height(lv_obj_get_style_text_font(name, 0)));
    lv_obj_move_to_index(name, 0);

    /* The bar: so far in accent on a sunken track, and a tick at the usual. */
    lv_obj_t *track = lv_obj_create(right);
    lv_obj_remove_style_all(track);
    lv_obj_set_scrollable(track, false);
    lv_obj_set_size(track, right_w, BAR_H);
    lv_obj_set_style_margin_top(track, 8, 0);
    lv_obj_set_style_radius(track, BAR_H / 2, 0);
    lv_obj_set_style_bg_color(track, birdy->sunken, 0);
    lv_obj_set_style_bg_opa(track, LV_OPA_COVER, 0);
    lv_obj_set_overflow_visible(track, true);
    if (bird->today > 0) {
        lv_obj_t *fill = lv_obj_create(track);
        lv_obj_remove_style_all(fill);
        lv_obj_set_size(fill, LV_MAX(BAR_H, right_w * bird->today / max), BAR_H);
        lv_obj_set_style_radius(fill, BAR_H / 2, 0);
        lv_obj_set_style_bg_color(fill, birdy->accent, 0);
        lv_obj_set_style_bg_opa(fill, LV_OPA_COVER, 0);
    }
    if (bird->usual_by_now >= 0) {
        lv_obj_t *tick = lv_obj_create(track);
        lv_obj_remove_style_all(tick);
        lv_obj_set_size(tick, TICK_W, TICK_H);
        lv_obj_set_pos(tick, right_w * bird->usual_by_now / max - TICK_W / 2, (BAR_H - TICK_H) / 2);
        lv_obj_set_style_radius(tick, TICK_W / 2, 0);
        lv_obj_set_style_bg_color(tick, birdy->ink, 0);
        lv_obj_set_style_bg_opa(tick, LV_OPA_COVER, 0);
    }
}

lv_obj_t *screen_top_five_create(const birdy_top_t *top, int n)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_all(col, 32, 0);
    lv_obj_set_style_pad_row(col, 14, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *head = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(head, W);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(head, 8, 0);
    lv_obj_set_style_margin_bottom(head, 6, 0);
    lv_obj_t *eyebrow = birdy_text(head, BIRDY_TEXT_EYEBROW, birdy->ink_3, "TOP FIVE");
    lv_obj_set_flex_grow(eyebrow, 1);
    legend_bar(head, 24, BAR_H, BAR_H / 2, birdy->accent);
    birdy_text(head, BIRDY_TEXT_AXIS, birdy->ink_3, "So far");
    lv_obj_t *gap = birdy_box(head, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(gap, 4);
    legend_bar(head, TICK_W, TICK_H, TICK_W / 2, birdy->ink);
    birdy_text(head, BIRDY_TEXT_AXIS, birdy->ink_3, "Usual by now");

    int max = 1;
    for (int i = 0; i < n; i++) {
        max = LV_MAX(max, LV_MAX(top[i].today, top[i].usual_by_now));
    }
    for (int i = 0; i < n; i++) {
        row(col, &top[i], max);
    }
    if (n == 0) {
        birdy_text(col, BIRDY_TEXT_BODY, birdy->ink_2, "Nothing heard yet today");
    }
    return scr;
}
