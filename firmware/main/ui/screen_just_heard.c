/* Just heard: the photo across the top, and under it the bird's name and when it was heard.
 * Out of reach, the same screen keeps the last bird and says since when Birdy can't be reached. */
#include <stdio.h>

#include "screens.h"
#include "theme.h"

#define PHOTO_H 256        /* a multiple of 8, as the JPEG decoder scales in steps of 8 */
#define PHOTO_H_STALE 216  /* shorter, to make room for the note */
#define PLAY 72

static lv_obj_t *play_button(lv_obj_t *parent)
{
    lv_obj_t *btn = lv_obj_create(parent);
    lv_obj_remove_style_all(btn);
    lv_obj_set_size(btn, PLAY, PLAY);
    lv_obj_set_style_radius(btn, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(btn, birdy->accent, 0);
    lv_obj_set_style_bg_opa(btn, LV_OPA_COVER, 0);
    lv_obj_t *icon = birdy_icon(btn, BIRDY_ICON_PLAY, 34, birdy->on_accent);
    lv_obj_center(icon);
    return btn;
}

static lv_obj_t *offline_note(lv_obj_t *parent, const char *since)
{
    lv_obj_t *note = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(note, LV_PCT(100));
    lv_obj_set_flex_align(note, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_hor(note, 20, 0);
    lv_obj_set_style_pad_ver(note, 12, 0);
    lv_obj_set_style_pad_column(note, 14, 0);
    lv_obj_set_style_radius(note, BIRDY_PX(BIRDY_RADIUS_MD), 0);
    lv_obj_set_style_bg_color(note, birdy->surface, 0);
    lv_obj_set_style_bg_opa(note, LV_OPA_COVER, 0);
    lv_obj_set_style_border_color(note, birdy->line, 0);
    lv_obj_set_style_border_width(note, 1, 0);

    birdy_icon(note, BIRDY_ICON_OFFLINE, 28, birdy->ink_3);
    char text[64];
    snprintf(text, sizeof(text), "Can't reach Birdy since %s", since);
    lv_obj_t *label = birdy_text(note, BIRDY_TEXT_CAPTION, birdy->ink_2, text);
    lv_obj_set_flex_grow(label, 1);
    return note;
}

lv_obj_t *screen_just_heard_create(const birdy_latest_t *latest, const char *unreachable_since)
{
    lv_obj_t *scr = birdy_screen_create();
    const int32_t photo_h = unreachable_since ? PHOTO_H_STALE : PHOTO_H;

    /* The photo, with the chips on it: what's notable at the top, the season at the bottom. */
    lv_obj_t *top = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_layout(top, LV_LAYOUT_NONE);
    lv_obj_set_size(top, 480, photo_h);
    photo_create(top, &latest->photo, 480, photo_h, 0);
    if (latest->notable) {
        lv_obj_t *chip = birdy_chip(top, birdy_palette_light.on_player, birdy_palette_light.field, latest->notable);
        /* Birdy's other note ("Outside its usual season: possibly a misidentification") is long. */
        lv_obj_set_style_max_width(lv_obj_get_child(chip, 0), 480 - 2 * 24 - BIRDY_PX(20), 0);
        lv_obj_set_pos(chip, 24, 24);
    }
    lv_obj_t *status = birdy_status_chip(top, latest->status);
    if (status) {
        birdy_chip_set_colors(status, birdy->page, LV_OPA_80, birdy->ink);
        lv_obj_align(status, LV_ALIGN_BOTTOM_LEFT, 24, -24);
    }

    /* Under it: the name, and when. */
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_pos(col, 0, photo_h);
    lv_obj_set_size(col, 480, 480 - photo_h);
    lv_obj_set_style_pad_hor(col, 32, 0);
    lv_obj_set_style_pad_top(col, unreachable_since ? 16 : 22, 0);
    lv_obj_set_style_pad_bottom(col, 24, 0);

    birdy_text(col, BIRDY_TEXT_EYEBROW, birdy->ink_3, unreachable_since ? "LAST HEARD" : "JUST HEARD");
    static const birdy_text_role_t NAME_ROLES[] = {BIRDY_TEXT_DISPLAY, BIRDY_TEXT_SECTION, BIRDY_TEXT_TAKEAWAY};
    const char *name = birdy_short_name(latest->common_name ? latest->common_name : "A bird");
    lv_obj_t *name_label = birdy_text_fit(col, NAME_ROLES, 3, birdy->ink, name, 416);
    lv_obj_set_style_margin_top(name_label, 2, 0);

    char when[40];
    if (latest->minutes_ago >= 0 && latest->minutes_ago < 60 && latest->time) {
        if (latest->minutes_ago < 1) {
            snprintf(when, sizeof(when), "%s · just now", latest->time);
        } else {
            snprintf(when, sizeof(when), "%s · %d min ago", latest->time, latest->minutes_ago);
        }
    } else {
        snprintf(when, sizeof(when), "%s", latest->time ? latest->time : "");
    }
    if (when[0]) {
        birdy_text(col, BIRDY_TEXT_BODY, birdy->ink_2, when);
    }

    if (unreachable_since) {
        lv_obj_t *note = offline_note(col, unreachable_since);
        lv_obj_set_style_margin_top(note, 12, 0);
    }

    /* Play, on the photo's lower edge. It plays nothing yet: the recording comes with Birdy's data. */
    lv_obj_t *play = play_button(scr);
    lv_obj_set_pos(play, 480 - 32 - PLAY, photo_h - PLAY / 2);
    return scr;
}
