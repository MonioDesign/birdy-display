/* Setup: a QR code that joins the phone to the display's own Wi-Fi, where the setup page waits. */
#include <stdio.h>
#include <string.h>

#include "screens.h"
#include "theme.h"

#define QR_MODULES 29 /* version 3, which a short Wi-Fi code fits in */
#define QR_PX 6       /* device pixels a module: whole pixels keep the edges sharp */

lv_obj_t *screen_setup_create(const char *network)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_all(col, 32, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    birdy_text(col, BIRDY_TEXT_EYEBROW, birdy->ink_3, "SET UP");
    lv_obj_t *title = birdy_text(col, BIRDY_TEXT_TAKEAWAY, birdy->ink, "Scan to set up");
    lv_obj_set_style_margin_top(title, 8, 0);

    /* The code, dark on light with its quiet zone, in a rounded light square. */
    const int32_t size = (QR_MODULES + 8) * QR_PX;
    lv_obj_t *card = lv_obj_create(col);
    lv_obj_remove_style_all(card);
    lv_obj_set_scrollable(card, false);
    lv_obj_set_size(card, size, size);
    lv_obj_set_style_margin_top(card, 20, 0);
    lv_obj_set_style_radius(card, BIRDY_PX(8), 0);
    lv_obj_set_style_clip_corner(card, true, 0);
    lv_obj_set_style_bg_color(card, birdy_palette_light.on_player, 0);
    lv_obj_set_style_bg_opa(card, LV_OPA_COVER, 0);

    char code[96];
    snprintf(code, sizeof(code), "WIFI:T:nopass;S:%s;;", network);
    lv_obj_t *qr = lv_qrcode_create(card);
    lv_qrcode_set_size(qr, size);
    lv_qrcode_set_quiet_zone(qr, true);
    lv_qrcode_set_dark_color(qr, birdy_palette_dark.page); /* dark on light, in either theme */
    lv_qrcode_set_light_color(qr, birdy_palette_light.on_player);
    lv_qrcode_update(qr, code, strlen(code));
    lv_obj_center(qr);

    /* Or by hand: the network's name, in bold. */
    lv_obj_t *spans = lv_spangroup_create(col);
    lv_obj_set_size(spans, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_style_margin_top(spans, 18, 0);
    lv_obj_set_style_text_font(spans, BIRDY_FONT_CAPTION, 0);
    lv_obj_set_style_text_color(spans, birdy->ink_2, 0);
    lv_span_set_text(lv_spangroup_add_span(spans), "Or join the Wi-Fi called ");
    lv_span_t *name = lv_spangroup_add_span(spans);
    lv_span_set_text(name, network);
    lv_style_set_text_font(lv_span_get_style(name), BIRDY_FONT_CHIP);
    lv_style_set_text_color(lv_span_get_style(name), birdy->ink);
    lv_spangroup_refresh(spans);
    return scr;
}
