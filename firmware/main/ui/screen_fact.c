/* A garden fact, from /api/insights `facts`, laid out as Birdy's fact share card: the headline's
 * number big when it has one, otherwise the bird for a fact about one bird, then the sentence and
 * its detail. */
#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>

#include "screens.h"
#include "theme.h"

#define W 416

/* Words that read well under a big number, as Birdy's share/payloads.js. */
static const char *UNITS[] = {"days", "day", "times", "calls", "seconds", "minutes", "hours", "weeks",
                              "months", "species", "kinds", "detections"};

typedef struct {
    char big[12];
    char unit[12];
    const char *rest; /* the headline after the number, when it starts with one; else NULL */
} big_number_t;

/* The headline's first number, as Birdy's bigNumber(): "1,482 calls in a single day" -> 1,482.
 * Not a time ("06:26") and not too long to be big. */
static bool big_number(const char *headline, big_number_t *out)
{
    memset(out, 0, sizeof(*out));
    const char *p = headline;
    while (*p && !isdigit((unsigned char)*p)) {
        p++;
    }
    if (!*p) {
        return false;
    }
    const char *end = p;
    for (const char *q = p; *q && (isdigit((unsigned char)*q) || *q == ',' || *q == '.' || *q == ':'); q++) {
        if (isdigit((unsigned char)*q)) {
            end = q + 1;
        }
    }
    const size_t n = end - p;
    if (n > 9 || memchr(p, ':', n)) {
        return false;
    }
    memcpy(out->big, p, n);

    const char *w = end;
    if (*w == ' ') {
        w++;
        size_t len = 0;
        while (isalpha((unsigned char)w[len])) {
            len++;
        }
        for (size_t i = 0; len && len < sizeof(out->unit) && i < sizeof(UNITS) / sizeof(UNITS[0]); i++) {
            if (strlen(UNITS[i]) == len && strncasecmp(w, UNITS[i], len) == 0) {
                memcpy(out->unit, w, len);
            }
        }
    }
    if (p == headline) {
        out->rest = end;
        while (*out->rest == ' ') {
            out->rest++;
        }
    }
    return true;
}

lv_obj_t *screen_fact_create(const birdy_fact_t *fact)
{
    lv_obj_t *scr = birdy_screen_create();
    lv_obj_t *col = birdy_box(scr, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_size(col, 480, 480);
    lv_obj_set_style_pad_all(col, 32, 0);
    lv_obj_set_flex_align(col, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_START);

    lv_obj_t *head = birdy_box(col, LV_FLEX_FLOW_ROW);
    lv_obj_set_width(head, W);
    lv_obj_set_flex_align(head, LV_FLEX_ALIGN_SPACE_BETWEEN, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    birdy_text(head, BIRDY_TEXT_EYEBROW, birdy->ink_3, "GARDEN FACT");
    if (fact->count > 1) {
        char of[16];
        snprintf(of, sizeof(of), "%d OF %d", fact->index, fact->count);
        birdy_text(head, BIRDY_TEXT_EYEBROW, birdy->ink_3, of);
    }

    lv_obj_t *body = birdy_box(col, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_width(body, W);
    const char *headline = fact->headline ? fact->headline : "";
    big_number_t big;
    if (big_number(headline, &big)) {
        lv_obj_t *line = birdy_box(body, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(line, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_END);
        lv_obj_set_style_pad_column(line, 16, 0);
        birdy_text(line, BIRDY_TEXT_HERO, birdy->accent, big.big);
        if (big.unit[0] && !big.rest) {
            lv_obj_t *unit = birdy_text(line, BIRDY_TEXT_TITLE, birdy->ink_2, big.unit);
            lv_obj_set_style_margin_bottom(unit, 10, 0);
        }
        if (big.rest) {
            headline = big.rest; /* the number is already there, big */
        }
    } else if (fact->common_name) {
        lv_obj_t *who = birdy_box(body, LV_FLEX_FLOW_ROW);
        lv_obj_set_flex_align(who, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
        lv_obj_set_style_pad_column(who, 16, 0);
        lv_obj_set_style_margin_bottom(who, 10, 0);
        photo_create(who, &fact->photo, 112, 112, LV_RADIUS_CIRCLE);
        birdy_status_chip(who, fact->status);
    }

    lv_obj_t *title = birdy_text(body, BIRDY_TEXT_TAKEAWAY, birdy->ink, headline);
    lv_obj_set_width(title, W);
    lv_obj_set_style_margin_top(title, 12, 0);
    lv_obj_t *detail = NULL;
    if (fact->detail) {
        detail = birdy_text(body, BIRDY_TEXT_SMALL, birdy->ink_2, fact->detail);
        lv_obj_set_width(detail, W);
        lv_obj_set_style_margin_top(detail, 14, 0);
    }

    /* A long fact: the finding matters more than its detail. */
    lv_obj_update_layout(scr);
    if (detail && lv_obj_get_height(head) + 16 + lv_obj_get_height(body) > 480 - 64) {
        lv_obj_set_hidden(detail, true);
    }
    return scr;
}
