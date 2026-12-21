/* A message from whoever gave the display, from the settings card's "message": shown the first time
 * the birds appear, until it's tapped, then never again (screens.c, settings.c). The words are
 * theirs, so the screen only fits them: Birdy's serif when they're short, stepping down as they
 * grow. */
#include "screens.h"
#include "theme.h"

#define W 400 /* 480 less the margins */

lv_obj_t *screen_message_create(const char *message)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_all(col, 40, 0);

    birdy_text(col, BIRDY_TEXT_EYEBROW, birdy->ink_3, "A MESSAGE");

    /* The words, in the middle of what's left */
    lv_obj_t *middle = birdy_box(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(middle, W);
    lv_obj_set_flex_grow(middle, 1);
    lv_obj_set_flex_align(middle, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *hint = birdy_text(col, BIRDY_TEXT_SMALL, birdy->ink_3, "Tap to see what Birdy has heard");
    lv_obj_set_width(hint, W);

    lv_obj_update_layout(scr);
    const int32_t room = lv_obj_get_height(middle) - 20;
    static const birdy_text_role_t ROLES[] = {BIRDY_TEXT_SECTION, BIRDY_TEXT_TAKEAWAY, BIRDY_TEXT_BODY,
                                              BIRDY_TEXT_SMALL};
    for (size_t i = 0; i < sizeof(ROLES) / sizeof(ROLES[0]); i++) {
        lv_obj_t *text = birdy_text(middle, ROLES[i], birdy->ink, message);
        lv_obj_set_width(text, W);
        lv_obj_update_layout(scr);
        if (lv_obj_get_height(text) <= room || i == sizeof(ROLES) / sizeof(ROLES[0]) - 1) {
            break; /* fits, or as small as it goes */
        }
        lv_obj_delete(text);
    }
    return scr;
}
