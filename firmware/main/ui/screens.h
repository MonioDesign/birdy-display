/* The screens. Each *_create() builds a whole screen from data in the shape of Birdy's API
 * (model.h) and returns it, not yet shown. Call everything here with the LVGL lock held. */
#pragma once

#include "live.h"
#include "lvgl.h"
#include "model.h"

/* Just heard. With `unreachable_since` ("10:12"), the last bird heard, and a note that Birdy
 * hasn't answered since then. */
lv_obj_t *screen_just_heard_create(const birdy_latest_t *latest, const char *unreachable_since);
lv_obj_t *screen_today_create(const birdy_today_t *today);
lv_obj_t *screen_top_five_create(const birdy_top_t *top, int n);
lv_obj_t *screen_fact_create(const birdy_fact_t *fact);
/* Setup: the QR code joins `network`, the display's own Wi-Fi. */
lv_obj_t *screen_setup_create(const char *network);
lv_obj_t *screen_night_create(const birdy_night_t *night);
/* A message from whoever gave the display (the card's "message"), until it's tapped. */
lv_obj_t *screen_message_create(const char *message);
/* A heading with a line or two under it: joining the Wi-Fi, looking for Birdy. Any part may be NULL. */
lv_obj_t *screen_status_create(const char *eyebrow, const char *title, const char *detail);

/* Which screen is showing. The day screens come first, in the order a swipe goes through them. */
typedef enum {
    SCREEN_JUST_HEARD,
    SCREEN_TODAY,
    SCREEN_TOP_FIVE,
    SCREEN_FACT,
    SCREEN_FACT_BIRD,
    SCREEN_DAY_COUNT, /* the rest are states, shown from the console for now */
    SCREEN_OUT_OF_REACH = SCREEN_DAY_COUNT,
    SCREEN_SETUP,
    SCREEN_NIGHT,
    SCREEN_DARK,   /* asleep: nothing lit (screens_sleep) */
    SCREEN_MESSAGE, /* the card's message, the first time the birds appear (screens_set_message) */
    SCREEN_STATUS, /* what the display is doing, before Birdy's data (screens_set_status) */
    SCREEN_COUNT,
} screen_id_t;

/* Show a screen, cutting or dipping through black from the one before (screens.c says why).
 * Built from Birdy's data once there is some, from the sample data until then. */
void screens_show(screen_id_t id);
/* By name, as `screen <name>` in the console: just-heard, today, top-five, fact, fact-bird,
 * out-of-reach, setup, night, dark, message, status. False if there is no such screen. */
bool screens_show_named(const char *name);
const char *screens_name(screen_id_t id);
screen_id_t screens_current(void);
/* The next or previous day screen (`step` +1 or -1), as a swipe does. */
void screens_step(int step);

/* Birdy's data, to show from now on; the screen showing is rebuilt with it. `live` stays the
 * caller's, unchanged, until the next call. The first call leaves the status screen for Just heard. */
void screens_set_live(const birdy_live_t *live);
/* A message to show first when Birdy's data arrives (and when the screen wakes, until then), until
 * it's tapped; then `seen` is called and it's gone. NULL or "" for none. Call before the data. */
void screens_set_message(const char *message, void (*seen)(void));
/* For the console: show `message` on the message screen to try its wording; never kept. */
void screens_preview_message(const char *message);
/* Before Birdy's data: show the status screen, saying this. Does nothing once there is data. */
void screens_set_status(const char *eyebrow, const char *title, const char *detail);

/* The night (night.c). Asleep: nothing lit, or the night screen with the time `now` and when it
 * wakes ("06:59"), and swipes and the idle rotation leave it alone. Awake: back to Just heard. */
void screens_sleep(void);
void screens_show_night(const char *now, const char *wake);
void screens_wake(void);
bool screens_asleep(void);

/* How screens change: a straight cut (the default), or a dip through black. */
void screens_set_dip(bool dip);
bool screens_get_dip(void);
