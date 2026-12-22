#include "theme.h"

#include <math.h>
#include <stdio.h>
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
    [BIRDY_TEXT_HERO] = {BIRDY_FONT_HERO, 56, 95, -20},
    [BIRDY_TEXT_DISPLAY] = {BIRDY_FONT_DISPLAY, 30, 115, -10},
    [BIRDY_TEXT_SECTION] = {BIRDY_FONT_SECTION, 24, 120, -10},
    [BIRDY_TEXT_TAKEAWAY] = {BIRDY_FONT_TAKEAWAY, 21, 128, 0},
    [BIRDY_TEXT_FIGURE] = {BIRDY_FONT_FIGURE, 40, 100, -10},
    [BIRDY_TEXT_TITLE] = {BIRDY_FONT_TITLE, 17, 130, 0},
    [BIRDY_TEXT_STAT] = {BIRDY_FONT_STAT, 24, 115, 0},
    [BIRDY_TEXT_BODY] = {BIRDY_FONT_BODY, 15, 150, 0},
    [BIRDY_TEXT_SMALL] = {BIRDY_FONT_SMALL, 13, 145, 0},
    [BIRDY_TEXT_CHIP] = {BIRDY_FONT_CHIP, 12, 167, 0}, /* line-height 1.25rem */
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

lv_obj_t *birdy_text_fit(lv_obj_t *parent, const birdy_text_role_t *roles, int n_roles, lv_color_t color,
                         const char *text, int32_t max_w)
{
    int pick = n_roles - 1;
    for (int i = 0; i < n_roles; i++) {
        const role_t *r = &ROLES[roles[i]];
        const int px = BIRDY_PX(r->css_px);
        lv_point_t size;
        lv_text_get_size(&size, text, r->font, (px * r->tracking) / 1000, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
        if (size.x <= max_w) {
            pick = i;
            break;
        }
    }
    lv_obj_t *label = birdy_text(parent, roles[pick], color, text);
    lv_obj_set_width(label, max_w);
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

lv_obj_t *birdy_chip(lv_obj_t *parent, lv_color_t bg, lv_color_t fg, const char *text)
{
    lv_obj_t *chip = birdy_box(parent, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(chip, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_bg_color(chip, bg, 0);
    lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(chip, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_pad_hor(chip, BIRDY_PX(10), 0);
    lv_obj_set_style_pad_ver(chip, BIRDY_PX(1), 0);
    lv_obj_set_style_pad_column(chip, BIRDY_PX(6), 0);
    birdy_text(chip, BIRDY_TEXT_CHIP, fg, text);
    return chip;
}

void birdy_chip_set_colors(lv_obj_t *chip, lv_color_t bg, lv_opa_t bg_opa, lv_color_t fg)
{
    lv_obj_set_style_bg_color(chip, bg, 0);
    lv_obj_set_style_bg_opa(chip, bg_opa, 0);
    lv_obj_t *label = lv_obj_get_child(chip, -1);
    if (label) {
        lv_obj_set_style_text_color(label, fg, 0);
    }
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
    if (!status) {
        return NULL;
    }
    const status_t *s = &STATUSES[5];
    for (size_t i = 0; i < sizeof(STATUSES) / sizeof(STATUSES[0]); i++) {
        if (strcmp(status, STATUSES[i].key) == 0) {
            s = &STATUSES[i];
        }
    }

    lv_obj_t *chip = birdy_chip(parent, birdy->sunken, birdy->ink_2, s->label);
    lv_obj_t *dot = lv_obj_create(chip);
    lv_obj_move_to_index(dot, 0);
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

    return chip;
}

static void icon_draw(lv_event_t *e)
{
    lv_obj_t *obj = lv_event_get_target_obj(e);
    lv_layer_t *layer = lv_event_get_layer(e);
    const birdy_icon_t icon = (birdy_icon_t)(uintptr_t)lv_event_get_user_data(e);
    const lv_color_t color = lv_obj_get_style_text_color(obj, 0);
    lv_area_t a;
    lv_obj_get_coords(obj, &a);
    const float s = (float)lv_area_get_width(&a) / 24.0f; /* drawn on a 24-unit grid, as an SVG icon */
#define X(u) (a.x1 + (u) * s)
#define Y(u) (a.y1 + (u) * s)

    if (icon == BIRDY_ICON_MINUS || icon == BIRDY_ICON_PLUS) {
        lv_draw_rect_dsc_t bar;
        lv_draw_rect_dsc_init(&bar);
        bar.bg_color = color;
        bar.radius = LV_RADIUS_CIRCLE;
        const lv_area_t h = {(int32_t)X(5), (int32_t)Y(10.75f), (int32_t)X(19) - 1, (int32_t)Y(13.25f) - 1};
        lv_draw_rect(layer, &bar, &h);
        if (icon == BIRDY_ICON_PLUS) {
            const lv_area_t v = {(int32_t)X(10.75f), (int32_t)Y(5), (int32_t)X(13.25f) - 1, (int32_t)Y(19) - 1};
            lv_draw_rect(layer, &bar, &v);
        }
        return;
    }

    if (icon == BIRDY_ICON_STOP) {
        lv_draw_rect_dsc_t rect;
        lv_draw_rect_dsc_init(&rect);
        rect.bg_color = color;
        rect.radius = (int32_t)(1.5f * s);
        const lv_area_t sq = {(int32_t)X(7), (int32_t)Y(7), (int32_t)X(17) - 1, (int32_t)Y(17) - 1};
        lv_draw_rect(layer, &rect, &sq);
        return;
    }

    if (icon == BIRDY_ICON_PLAY) {
        lv_draw_triangle_dsc_t tri;
        lv_draw_triangle_dsc_init(&tri);
        tri.color = color;
        tri.p[0] = (lv_point_precise_t){X(8), Y(5)};
        tri.p[1] = (lv_point_precise_t){X(19), Y(12)};
        tri.p[2] = (lv_point_precise_t){X(8), Y(19)};
        lv_draw_triangle(layer, &tri);
        return;
    }

    lv_draw_arc_dsc_t arc;
    lv_draw_arc_dsc_init(&arc);
    arc.color = color;
    arc.width = (int32_t)(2 * s + 0.5f);
    arc.rounded = 1;
    if (icon == BIRDY_ICON_MOON) {
        /* A crescent outline: the long way round one circle, and back inside a second one that
         * overlaps it (the mockup's SVG path "M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z").
         * LVGL's angles run clockwise from 3 o'clock; the radius is the stroke's outer edge. */
        arc.radius = (uint16_t)(9 * s);
        arc.center = (lv_point_t){(int32_t)X(12.6f), (int32_t)Y(11.4f)};
        arc.start_angle = 23;
        arc.end_angle = 247;
        lv_draw_arc(layer, &arc);
        arc.center = (lv_point_t){(int32_t)X(16.9f), (int32_t)Y(7.1f)};
        arc.start_angle = 67;
        arc.end_angle = 203;
        lv_draw_arc(layer, &arc);
        return;
    }

    /* Offline: three arcs and a dot, as Wi-Fi, and a stroke through them. */
    static const float RADII[] = {14, 9.5f, 5};
    arc.center = (lv_point_t){(int32_t)X(12), (int32_t)Y(20)};
    arc.start_angle = 225;
    arc.end_angle = 315;
    for (int i = 0; i < 3; i++) {
        arc.radius = (uint16_t)(RADII[i] * s);
        lv_draw_arc(layer, &arc);
    }
    arc.radius = (uint16_t)(1.2f * s);
    arc.start_angle = 0;
    arc.end_angle = 360;
    arc.width = arc.radius;
    lv_draw_arc(layer, &arc);

    lv_draw_line_dsc_t line;
    lv_draw_line_dsc_init(&line);
    line.color = color;
    line.width = (int32_t)(2 * s + 0.5f);
    line.round_start = line.round_end = 1;
    line.p1 = (lv_point_precise_t){X(3), Y(3)};
    line.p2 = (lv_point_precise_t){X(21), Y(21)};
    lv_draw_line(layer, &line);
#undef X
#undef Y
}

lv_obj_t *birdy_icon(lv_obj_t *parent, birdy_icon_t icon, int32_t size, lv_color_t color)
{
    lv_obj_t *obj = lv_obj_create(parent);
    lv_obj_remove_style_all(obj);
    lv_obj_set_size(obj, size, size);
    lv_obj_set_style_text_color(obj, color, 0);
    lv_obj_add_event_cb(obj, icon_draw, LV_EVENT_DRAW_MAIN, (void *)(uintptr_t)icon);
    return obj;
}

const char *birdy_format_int(char *buf, size_t len, int n)
{
    char digits[16];
    snprintf(digits, sizeof(digits), "%d", n < 0 ? -n : n);
    const size_t nd = strlen(digits);
    size_t o = 0;
    if (n < 0 && o + 1 < len) {
        buf[o++] = '-';
    }
    for (size_t i = 0; i < nd && o + 1 < len; i++) {
        if (i > 0 && (nd - i) % 3 == 0 && o + 1 < len) {
            buf[o++] = ',';
        }
        buf[o++] = digits[i];
    }
    buf[o] = '\0';
    return buf;
}

const char *birdy_short_name(const char *name)
{
    static const char *PREFIXES[] = {"Eurasian ", "European ", "Common ", "Northern "};
    for (size_t i = 0; name && i < sizeof(PREFIXES) / sizeof(PREFIXES[0]); i++) {
        const size_t n = strlen(PREFIXES[i]);
        if (strncmp(name, PREFIXES[i], n) == 0 && name[n]) {
            return name + n;
        }
    }
    return name;
}

int birdy_seq_step(int value, int max)
{
    if (value <= 0 || max <= 0) {
        return 0;
    }
    int step = (int)ceilf(sqrtf((float)value / (float)max) * (BIRDY_SEQ_STEPS - 1));
    return step < 1 ? 1 : (step > BIRDY_SEQ_STEPS - 1 ? BIRDY_SEQ_STEPS - 1 : step);
}
