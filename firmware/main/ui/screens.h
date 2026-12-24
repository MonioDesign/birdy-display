/* The screens. Each *_create() builds a whole screen from data in the shape of Birdy's API
 * (model.h) and returns it, not yet shown. Call everything here with the LVGL lock held. */
#pragma once

#include "live.h"
#include "lvgl.h"
#include "model.h"

/* Just heard. With `unreachable_since` ("10:12"), the last bird heard, and a note that Birdy
 * hasn't answered since then. */
/* The settings screen's levels and lines. */
typedef enum {
    SETTING_VOLUME,
    SETTING_BRIGHTNESS,
    SETTING_AUTOPLAY,
} setting_t;
/* Birdy's light or dark colours, or light by day and dark from dusk. Kept in NVS as these numbers. */
typedef enum {
    THEME_AUTO,
    THEME_LIGHT,
    THEME_DARK,
} birdy_theme_t;
typedef struct {
    int volume, brightness; /* percent */
    birdy_theme_t theme;
    bool autoplay;          /* play each new bird's recording as it's heard */
    const char *wifi, *birdy, *firmware; /* how it's connected, for when something isn't working */
} birdy_settings_view_t;
lv_obj_t *screen_settings_create(const birdy_settings_view_t *v);
/* From the settings screen: a level up (+1) or down (-1) a step, applied now; the new level. */
int screens_setting_step(setting_t which, int dir);
void screens_setting_autoplay(bool on);
void screens_setting_theme(birdy_theme_t theme);
/* Its Done: back to the screen it was opened from. */
void screens_settings_done(void);

lv_obj_t *screen_just_heard_create(const birdy_latest_t *latest, const char *unreachable_since);
/* Its play button as stop (a recording loading or playing) or play, faded when the recording
 * couldn't be had (`missing`): a tap tries again. */
void screen_just_heard_set_playing(lv_obj_t *scr, bool playing, bool missing);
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
    SCREEN_MESSAGE, /* the card's message, before the birds at each power-on (screens_set_message) */
    SCREEN_SETTINGS, /* press and hold a day screen: volume, brightness, autoplay */
    SCREEN_STATUS, /* what the display is doing, before Birdy's data (screens_set_status) */
    SCREEN_COUNT,
} screen_id_t;

/* Show a screen, cutting or dipping through black from the one before (screens.c says why).
 * Built from Birdy's data once there is some, from the sample data until then. */
void screens_show(screen_id_t id);
/* A screen's name, as `screen <name>` in the console: just-heard, today, top-five, fact, fact-bird,
 * out-of-reach, setup, night, dark, message, status, settings. */
const char *screens_name(screen_id_t id);
screen_id_t screens_current(void);
/* The next or previous day screen (`step` +1 or -1), as a swipe does. */
void screens_step(int step);

/* Birdy's data, to show from now on; the screen showing is rebuilt with it. `live` stays the
 * caller's, unchanged, until the next call. The first call leaves the status screen for Just heard. */
void screens_set_live(const birdy_live_t *live);
/* A message to show first when Birdy's data arrives or the demo starts (and when the screen wakes),
 * until it's tapped; then it's gone until the next power-on. NULL or "" for none. Call before either. */
void screens_set_message(const char *message);
/* The play button on Just heard: play the latest bird's recording, or stop it. What it did, as a
 * sentence for the console. Leaving Just heard stops it too. */
const char *screens_play_tapped(void);
bool screens_playing(void);
/* Whether `file` is the recording that last couldn't be played. */
bool screens_recording_missing(const char *file);
/* For the console: show `message` on the message screen to try its wording; never kept. */
void screens_preview_message(const char *message);
/* The settings kept on the display (not the card): whether new birds play as they're heard, the
 * theme, and `save`, called in LVGL's task when the settings screen is left with something changed.
 * Volume and brightness live in audio.c and night.c. */
void screens_set_settings(bool autoplay, birdy_theme_t theme,
                          void (*save)(int volume, int brightness, bool autoplay, birdy_theme_t theme));
/* For the console: another theme until the next restart (the settings screen keeps one). */
void screens_set_theme(birdy_theme_t theme);
birdy_theme_t screens_theme(void);
/* From night.c, with the LVGL lock held: whether it's day (or the clock isn't known yet), for the
 * Auto theme: light by day, dark from dusk. The night screens are dark whatever the theme. */
void screens_set_daylight(bool day);
/* Before Birdy's data: show the status screen, saying this. Does nothing once there is data. */
void screens_set_status(const char *eyebrow, const char *title, const char *detail);
/* Nothing to join yet (no Wi-Fi on the card or saved), or the card asks for the demo: the message first, if there is one, then
 * the sample birds, marked as a sample, with the status screen (set first) among them. Swipes and
 * the idle rotation go through them all. Until the next restart. */
void screens_start_demo(void);

/* The night (night.c). Asleep: nothing lit, or the night screen with the time `now` and when it
 * wakes ("06:59"), and swipes and the idle rotation leave it alone. Awake: back to Just heard. */
void screens_sleep(void);
void screens_show_night(const char *now, const char *wake);
void screens_wake(void);
bool screens_asleep(void);

/* How screens change: a straight cut (the default), or a dip through black. */
void screens_set_dip(bool dip);
/* Show the sample data (and its credited photos) instead of Birdy's: for pictures of the screens
 * that hold nothing from a real garden. Until turned off or the next restart. */
void screens_set_sample(bool sample);
bool screens_get_dip(void);
