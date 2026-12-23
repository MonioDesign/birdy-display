/* Settings: press and hold any day screen. Volume and brightness in steps of ten, the theme, playing
 * new birds as they're heard, and a few lines on how the display is connected, for when something
 * isn't working. Changes apply at once; screens.c keeps them when the screen is left. */
#include <stdio.h>

#include "screens.h"
#include "theme.h"

#define W 400
#define ROW_H 60
#define STEP 48 /* the − and + buttons */

static lv_obj_t *s_value[SETTING_AUTOPLAY]; /* the numbers, for the buttons to change */

static void show_value(setting_t which, int value)
{
    char text[8];
    snprintf(text, sizeof(text), "%d%%", value);
    lv_label_set_text(s_value[which], text);
}

/* user_data: the setting times two, plus one for +. */
static void on_step(lv_event_t *e)
{
    const intptr_t code = (intptr_t)lv_event_get_user_data(e);
    const setting_t which = (setting_t)(code / 2);
    show_value(which, screens_setting_step(which, code % 2 ? 1 : -1));
}

static void on_autoplay(lv_event_t *e)
{
    screens_setting_autoplay(lv_obj_has_state(lv_event_get_target_obj(e), LV_STATE_CHECKED));
}

static void on_theme(lv_event_t *e)
{
    screens_setting_theme((birdy_theme_t)(intptr_t)lv_event_get_user_data(e));
}

static void on_done(lv_event_t *e)
{
    screens_settings_done();
}

/* A setting: its name on the left, its control (added to what this returns) on the right, in line
 * with the name; a note, if any, under both, the full width, so it never runs into the control. */
static lv_obj_t *row(lv_obj_t *parent, const char *label, const char *note)
{
    lv_obj_t *r = birdy_box(parent, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(r, W);
    lv_obj_set_style_min_height(r, ROW_H, 0);
    lv_obj_set_flex_align(r, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);
    lv_obj_set_style_pad_ver(r, 4, 0);
    lv_obj_set_style_border_side(r, LV_BORDER_SIDE_BOTTOM, 0);
    lv_obj_set_style_border_color(r, birdy->line, 0);
    lv_obj_set_style_border_width(r, 1, 0);
    lv_obj_t *line = birdy_box(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(line, W);
    lv_obj_set_flex_align(line, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    birdy_text(line, BIRDY_TEXT_TITLE, birdy->ink, label);
    if (note) {
        lv_obj_t *n = birdy_text(r, BIRDY_TEXT_CAPTION, birdy->ink_3, note);
        lv_obj_set_width(n, W);
        lv_obj_set_style_margin_top(n, 2, 0);
    }
    return line;
}

static void round_button(lv_obj_t *parent, birdy_icon_t sign, intptr_t code)
{
    lv_obj_t *btn = lv_obj_create(parent);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, STEP, STEP);
    lv_obj_set_ext_click_area(btn, 8);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn, birdy->surface, 0);
    lv_obj_set_style_bg_color(btn, birdy->sunken, LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(btn, birdy->line, 0);
    lv_obj_set_style_border_width(btn, 2, 0);
    lv_obj_t *icon = birdy_icon(btn, sign, 30, birdy->ink);
    lv_obj_center(icon);
    lv_obj_set_clickable(icon, false); /* the button takes the tap */
    lv_obj_add_event_cb(btn, on_step, LV_EVENT_CLICKED, (void *)code);
}

static void stepper(lv_obj_t *r, setting_t which, int value)
{
    lv_obj_t *box = birdy_box(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(box, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    round_button(box, BIRDY_ICON_MINUS, which * 2);
    /* The name's size, and as wide as "100%" needs, so it never wraps */
    s_value[which] = birdy_text(box, BIRDY_TEXT_TITLE, birdy->ink, "");
    lv_obj_set_style_min_width(s_value[which], 96, 0);
    lv_obj_set_style_text_align(s_value[which], LV_TEXT_ALIGN_CENTER, 0);
    show_value(which, value);
    round_button(box, BIRDY_ICON_PLUS, which * 2 + 1);
}

static void toggle(lv_obj_t *r, bool on)
{
    lv_obj_t *sw = lv_switch_create(r);
    lv_obj_set_size(sw, 92, 50);
    lv_obj_set_ext_click_area(sw, 12);
    lv_obj_set_style_bg_color(sw, birdy->sunken, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(sw, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_border_color(sw, birdy->line, LV_PART_MAIN);
    lv_obj_set_style_border_width(sw, 2, LV_PART_MAIN);
    lv_obj_set_style_bg_color(sw, birdy->sunken, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(sw, birdy->accent, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_color(sw, birdy->ink_3, LV_PART_KNOB);
    lv_obj_set_style_bg_color(sw, birdy->on_accent, LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_pad_all(sw, -6, LV_PART_KNOB);
    if (on) {
        lv_obj_add_state(sw, LV_STATE_CHECKED);
    }
    lv_obj_add_event_cb(sw, on_autoplay, LV_EVENT_VALUE_CHANGED, NULL);
}

/* Auto, Light and Dark side by side, the one chosen filled. Choosing rebuilds the screen. */
static void themes(lv_obj_t *r, birdy_theme_t chosen)
{
    static const char *NAMES[] = {"Auto", "Light", "Dark"};
    lv_obj_t *box = birdy_box(r, LV_FLEX_FLOW_ROW);
    lv_obj_set_style_pad_all(box, 3, 0);
    lv_obj_set_style_pad_column(box, 2, 0);
    lv_obj_set_style_radius(box, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(box, birdy->sunken, 0);
    lv_obj_set_style_bg_opa(box, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(box, birdy->line, 0);
    lv_obj_set_style_border_width(box, 2, 0);
    for (int t = THEME_AUTO; t <= THEME_DARK; t++) {
        const bool on = t == (int)chosen;
        lv_obj_t *seg = birdy_box(box, LV_FLEX_FLOW_ROW);
        lv_obj_set_size(seg, 84, 40);
        lv_obj_set_flex_align(seg, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_radius(seg, LV_RADIUS_CIRCLE, 0);
        lv_obj_set_style_bg_color(seg, birdy->accent, 0);
        lv_obj_set_style_bg_opa(seg, on ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
        lv_obj_t *label = birdy_text(seg, BIRDY_TEXT_CHIP, on ? birdy->on_accent : birdy->ink_2, NAMES[t]);
        lv_obj_set_clickable(label, false); /* the segment takes the tap */
        lv_obj_set_clickable(seg, true);
        lv_obj_set_ext_click_area(seg, 6);
        lv_obj_add_event_cb(seg, on_theme, LV_EVENT_CLICKED, (void *)(intptr_t)t);
    }
}

lv_obj_t *screen_settings_create(const birdy_settings_view_t *v)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_hor(col, 40, 0);
    lv_obj_set_style_pad_top(col, 16, 0);

    lv_obj_t *top = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(top, W);
    lv_obj_set_flex_align(top, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_margin_bottom(top, 2, 0);
    birdy_text(top, BIRDY_TEXT_EYEBROW, birdy->ink_3, "SETTINGS");
    lv_obj_t *done = birdy_chip(top, birdy->accent, birdy->on_accent, "Done");
    lv_obj_set_style_pad_ver(done, 10, 0);
    lv_obj_set_style_pad_hor(done, 28, 0);
    lv_obj_set_ext_click_area(done, 12);
    lv_obj_set_clickable(done, true);
    lv_obj_add_event_cb(done, on_done, LV_EVENT_CLICKED, NULL);

    stepper(row(col, "Volume", NULL), SETTING_VOLUME, v->volume);
    stepper(row(col, "Brightness", NULL), SETTING_BRIGHTNESS, v->brightness);
    themes(row(col, "Theme", NULL), v->theme);
    toggle(row(col, "Play new birds", "Each one's song, as it's heard"), v->autoplay);

    lv_obj_t *about = birdy_box(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(about, W);
    lv_obj_set_style_margin_top(about, 8, 0);
    lv_obj_set_style_pad_row(about, 0, 0);
    const char *lines[] = {v->wifi, v->birdy, v->firmware};
    for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++) {
        if (lines[i] && lines[i][0]) {
            lv_obj_t *label = birdy_text(about, BIRDY_TEXT_CAPTION, birdy->ink_3, lines[i]);
            lv_obj_set_width(label, W);
        }
    }
    return scr;
}
