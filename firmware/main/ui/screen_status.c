/* What the display is doing when it has nothing of Birdy's to show yet: joining the Wi-Fi, looking
 * for Birdy, or waiting for its settings card. A heading and a line or two, centred. */
#include "screens.h"
#include "theme.h"

lv_obj_t *screen_status_create(const char *eyebrow, const char *title, const char *detail)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_all(col, 40, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    if (eyebrow) {
        birdy_text(col, BIRDY_TEXT_EYEBROW, birdy->ink_3, eyebrow);
    }
    if (title) {
        lv_obj_t *t = birdy_text(col, BIRDY_TEXT_TAKEAWAY, birdy->ink, title);
        lv_obj_set_width(t, 400);
        lv_obj_set_style_margin_top(t, 10, 0);
    }
    if (detail) {
        lv_obj_t *d = birdy_text(col, BIRDY_TEXT_BODY, birdy->ink_2, detail);
        lv_obj_set_width(d, 400);
        lv_obj_set_style_margin_top(d, 14, 0);
        /* A long explanation (what's wrong with the settings card) steps down to fit */
        lv_obj_update_layout(scr);
        int32_t h = 0;
        for (uint32_t i = 0; i < lv_obj_get_child_count(col); i++) {
            h += lv_obj_get_height(lv_obj_get_child(col, i)) + 14;
        }
        if (h > 480 - 2 * 40) {
            lv_obj_delete(d);
            d = birdy_text(col, BIRDY_TEXT_SMALL, birdy->ink_2, detail);
            lv_obj_set_width(d, 400);
            lv_obj_set_style_margin_top(d, 14, 0);
        }
    }
    return scr;
}
