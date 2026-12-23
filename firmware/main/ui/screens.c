/* Moving between the screens: by swipe through the day screens, by themselves when nobody's
 * touching it, or by name from the console.
 *
 * Left and right go through Just heard, Today, Top five and a fact; on the fact, a tap or a swipe up
 * goes to the next fact and a swipe down to the one before. Left alone for a minute, it moves on
 * every 30 s, a new fact each time round, and goes back to Just heard for a bird Birdy calls notable
 * ("First this week"). Every bird would be too often: in a garden it's one a minute or more.
 *
 * Screens change on LVGL's next cycle (lv_async_call), never inside the touch's event: loading a
 * screen deletes the old one, and LVGL is still delivering the event to it.
 *
 * At night (night.c) the screen is asleep: black, or the night screen when touched, and nothing
 * moves it on. Day or night, every few minutes the whole layout moves a few pixels, so nothing
 * stays on the same pixels of the AMOLED for hours.
 *
 * The screens show Birdy's data once there is some (screens_set_live), and are rebuilt each time it
 * changes; before that, a status screen says how far the display has got. The console can still show
 * any screen from the sample data until the first data arrives.
 *
 * With nothing to join yet (screens_start_demo: no Wi-Fi on the card or saved, as it comes out of the
 * box), it shows the sample birds, marked as a sample, with the status screen saying what to put on
 * the card among them: swipes and the idle rotation go through them all. The card's message comes
 * first, so it's the first thing seen.
 *
 * A change of screen is a straight cut, or (`transition dip` in the console) a dip through black:
 * the panel dims (Birdy's fast motion), the new screen is drawn while it's dark, and it comes back
 * up (base motion). Only the panel's brightness changes, so the dip is smooth; a cross-fade in
 * LVGL redraws all 480 x 480 for every step, which this panel's link and the software rotation
 * can't do quickly enough. */
#include <string.h>

#include <stdint.h>
#include <stdio.h>

#include "audio.h"
#include "birdy.h"
#include "display.h"
#include "esp_app_desc.h"
#include "night.h"
#include "esp_log.h"
#include "live.h"
#include "sample.h"
#include "screens.h"
#include "theme.h"

static const char *TAG = "screens";

#define SETUP_NETWORK "Birdy Display"

static const char *NAMES[SCREEN_COUNT] = {
    [SCREEN_JUST_HEARD] = "just-heard",
    [SCREEN_TODAY] = "today",
    [SCREEN_TOP_FIVE] = "top-five",
    [SCREEN_FACT] = "fact",
    [SCREEN_FACT_BIRD] = "fact-bird",
    [SCREEN_OUT_OF_REACH] = "out-of-reach",
    [SCREEN_SETUP] = "setup",
    [SCREEN_NIGHT] = "night",
    [SCREEN_DARK] = "dark",
    [SCREEN_MESSAGE] = "message",
    [SCREEN_SETTINGS] = "settings",
    [SCREEN_STATUS] = "status",
};

static screen_id_t s_current = SCREEN_JUST_HEARD; /* showing, or about to be */
static bool s_dip;                                 /* dip through black, rather than cut */
static bool s_dimming;                             /* dimming down, to show s_current */
static uint32_t s_t0;                              /* when the change began, for the log */
static int32_t s_dim = 255;                        /* where the dip has got to */

#define IDLE_STEP_MS 30000        /* left alone, a new screen this often */
#define IDLE_AFTER_TOUCH_MS 60000 /* ...starting this long after the last touch */
#define SETTINGS_IDLE_MS 30000    /* the settings screen, left alone, closes itself */

static const birdy_live_t *s_live; /* Birdy's data, or NULL before the first */
static int s_fact;                 /* which of the facts the fact screen shows */
static uint32_t s_shown_at;        /* lv_tick_get() when this screen was shown */
static bool s_swiped;              /* this touch was a swipe, so it isn't a tap too */
static char s_notable[96];         /* the notable bird last shown for: "Redwing 13:52" */
static char s_status[3][192];      /* the status screen's eyebrow, title and detail */
static bool s_asleep;              /* night: dark or the night screen, and nothing moves it on */
static char s_night_now[6];        /* the night screen's time and when it wakes, from night.c */
static char s_night_wake[6];
static char s_message[400];        /* the card's message, until it's tapped; "" once it has been */
static void (*s_message_seen)(void);
static char s_preview[400];        /* the console's message to try: shown, never kept */

/* Burn-in: the layout moves round these offsets, a step every few minutes. 4 px is a third of a
 * millimetre, too little to see, and spreads every edge over nine places. */
#define DRIFT_EVERY_MS (5 * 60 * 1000)
static const int8_t DRIFT[][2] = {{0, 0}, {4, 0}, {4, 4}, {0, 4}, {-4, 4}, {-4, 0}, {-4, -4}, {0, -4}, {4, -4}};
#define DRIFTS (int)(sizeof(DRIFT) / sizeof(DRIFT[0]))
static int s_drift;
static lv_timer_t *s_drift_timer;
static lv_timer_t *s_audio_timer;
static bool s_audio_busy;          /* what the play button last showed: playing (or loading) */
static bool s_reload_pending;      /* Birdy's data changed while a recording played: rebuild after */
static char s_playing_file[128];   /* the recording last asked for */
static char s_missing_file[128];   /* the recording that last couldn't be had, or "" */
static char s_heard_file[128];     /* the latest bird's recording, to tell a new bird by */
static bool s_autoplay;            /* play each new bird as it's heard (the settings screen) */
static bool s_autoplay_pending;    /* a new bird to play once the one playing has finished */
static birdy_theme_t s_theme;      /* the settings screen's Theme */
static bool s_daylight = true;     /* day, or no clock yet: night.c says when it isn't */
static void (*s_save)(int volume, int brightness, bool autoplay, birdy_theme_t theme);
static bool s_settings_dirty;      /* changed on the settings screen, not saved yet */
static screen_id_t s_settings_from = SCREEN_JUST_HEARD; /* where the settings screen goes back to */
static bool s_sample;              /* the sample data even with Birdy's (the console's sample on) */
static bool s_demo;                /* nothing to join yet: the sample birds, and the status among them */

/* Nothing heard yet: a Birdy with no detections at all. */
static lv_obj_t *nothing_yet(const char *eyebrow, const char *title)
{
    return screen_status_create(eyebrow, title, "Birdy hasn't heard anything yet. Birds will appear here as they're heard.");
}

/* With Birdy's data: the screen, or NULL to fall back to the sample. */
static lv_obj_t *build_live(screen_id_t id)
{
    const birdy_live_t *l = s_live;
    birdy_latest_t latest = l->latest ? *l->latest : (birdy_latest_t){0};
    if (l->unreachable_since) {
        latest.minutes_ago = -1; /* "1 min ago" would stay frozen while Birdy is away: the time alone */
    }
    switch (id) {
    case SCREEN_JUST_HEARD:
        return l->latest ? screen_just_heard_create(&latest, l->unreachable_since)
                         : nothing_yet("JUST HEARD", "Nothing heard yet");
    case SCREEN_OUT_OF_REACH:
        if (!l->latest) {
            return NULL;
        }
        latest.minutes_ago = -1;
        return screen_just_heard_create(&latest, l->unreachable_since ? l->unreachable_since : "--:--");
    case SCREEN_TODAY:
        return l->today ? screen_today_create(l->today) : nothing_yet("TODAY SO FAR", "Nothing heard yet");
    case SCREEN_TOP_FIVE:
        return screen_top_five_create(l->top, l->top_n);
    case SCREEN_FACT:
        return l->fact_n ? screen_fact_create(&l->facts[((s_fact % l->fact_n) + l->fact_n) % l->fact_n]) : NULL;
    case SCREEN_FACT_BIRD:
        /* From the console: the next fact about one bird */
        for (int i = 0; i < l->fact_n; i++) {
            const birdy_fact_t *f = &l->facts[(s_fact + i) % l->fact_n];
            if (f->common_name) {
                return screen_fact_create(f);
            }
        }
        return NULL;
    default:
        return NULL;
    }
}

static lv_obj_t *build(screen_id_t id)
{
    if (id == SCREEN_STATUS) {
        return screen_status_create(s_status[0][0] ? s_status[0] : NULL, s_status[1], s_status[2][0] ? s_status[2] : NULL);
    }
    lv_obj_t *scr = s_live && !s_sample ? build_live(id) : NULL;
    if (scr) {
        return scr;
    }
    switch (id) {
    case SCREEN_JUST_HEARD:
        return screen_just_heard_create(sample_latest(), NULL);
    case SCREEN_TODAY:
        return screen_today_create(sample_today());
    case SCREEN_TOP_FIVE:
        return screen_top_five_create(sample_top(), BIRDY_TOP);
    case SCREEN_FACT:
        return screen_fact_create(sample_fact_number());
    case SCREEN_FACT_BIRD:
        return screen_fact_create(sample_fact_bird());
    case SCREEN_OUT_OF_REACH:
        return screen_just_heard_create(sample_last_heard(), "10:12");
    case SCREEN_SETUP:
        return screen_setup_create(SETUP_NETWORK);
    case SCREEN_NIGHT:
        if (s_night_now[0]) {
            const birdy_night_t night = {
                .now = s_night_now,
                .wake = s_night_wake[0] ? s_night_wake : NULL,
                .today = s_live ? s_live->today : NULL,
            };
            return screen_night_create(&night);
        }
        return screen_night_create(sample_night());
    case SCREEN_MESSAGE:
        return screen_message_create(s_preview[0] ? s_preview
                                     : s_message[0] ? s_message
                                                  : "A message from whoever gave you this display goes here, "
                                                    "written on its settings card. It shows once, until it's tapped.");
    case SCREEN_SETTINGS: {
        char wifi[64], birdy_line[192], firmware[64];
        birdy_describe(wifi, sizeof(wifi), birdy_line, sizeof(birdy_line));
        if (s_demo) { /* nothing is being joined, so not "Joining the Wi-Fi" */
            snprintf(wifi, sizeof(wifi), "No Wi-Fi set up yet");
            snprintf(birdy_line, sizeof(birdy_line), "Birdy: put its address on the settings card");
        }
        snprintf(firmware, sizeof(firmware), "Firmware %s", esp_app_get_description()->version);
        const birdy_settings_view_t v = {
            .volume = audio_volume(),
            .brightness = night_day_brightness(),
            .autoplay = s_autoplay,
            .theme = s_theme,
            .wifi = wifi,
            .birdy = birdy_line,
            .firmware = firmware,
        };
        return screen_settings_create(&v);
    }
    case SCREEN_DARK: {
        /* Black, not the page colour: an AMOLED's black pixels are off */
        lv_obj_t *dark = birdy_screen_create();
        lv_obj_set_style_bg_color(dark, lv_color_black(), 0);
        return dark;
    }
    default:
        return NULL;
    }
}

typedef enum {
    GO_NEXT,      /* the next day screen, as a swipe left */
    GO_PREV,
    GO_FACT_NEXT, /* on the fact screen: the next fact */
    GO_FACT_PREV,
    GO_SETTINGS,  /* press and hold */
    GO_BACK,      /* the settings screen's Done */
} go_t;

static void go(void *what)
{
    if (s_asleep) {
        return; /* the night screen stays until night.c lets it go dark */
    }
    if (s_current == SCREEN_MESSAGE) { /* any touch: read, and on to the birds */
        if (s_preview[0]) {
            s_preview[0] = '\0'; /* only tried: the card's message, if any, is still to come */
        } else if (s_message[0]) {
            ESP_LOGI(TAG, "The message has been seen");
            s_message[0] = '\0';
            if (s_message_seen) {
                s_message_seen();
            }
        }
        screens_show(s_live || s_demo ? SCREEN_JUST_HEARD : SCREEN_STATUS);
        return;
    }
    switch ((go_t)(intptr_t)what) {
    case GO_NEXT:
        screens_step(1);
        break;
    case GO_PREV:
        screens_step(-1);
        break;
    case GO_FACT_NEXT:
    case GO_FACT_PREV:
        if (s_current == SCREEN_FACT && s_live && s_live->fact_n > 1) {
            s_fact += (go_t)(intptr_t)what == GO_FACT_NEXT ? 1 : -1;
            screens_show(SCREEN_FACT);
        }
        break;
    case GO_SETTINGS:
        if ((s_live || s_demo) && (s_current < SCREEN_DAY_COUNT || s_current == SCREEN_OUT_OF_REACH ||
                                   (s_demo && s_current == SCREEN_STATUS))) {
            s_settings_from = s_current;
            screens_show(SCREEN_SETTINGS);
        }
        break;
    case GO_BACK:
        if (s_current == SCREEN_SETTINGS) {
            screens_show(s_settings_from);
        }
        break;
    }
}

static void later(go_t what)
{
    lv_async_call(go, (void *)(intptr_t)what);
}

static void on_touch(lv_event_t *e)
{
    switch (lv_event_get_code(e)) {
    case LV_EVENT_PRESSED:
        s_swiped = false;
        break;
    case LV_EVENT_GESTURE: {
        s_swiped = true;
        const lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
        if (dir == LV_DIR_LEFT) {
            later(GO_NEXT);
        } else if (dir == LV_DIR_RIGHT) {
            later(GO_PREV);
        } else if (dir == LV_DIR_TOP) {
            later(GO_FACT_NEXT);
        } else if (dir == LV_DIR_BOTTOM) {
            later(GO_FACT_PREV);
        }
        break;
    }
    case LV_EVENT_CLICKED:
        if (!s_swiped) { /* LVGL sends a click at the end of a swipe too */
            later(GO_FACT_NEXT);
        }
        break;
    case LV_EVENT_LONG_PRESSED:
        later(GO_SETTINGS);
        break;
    default:
        break;
    }
}

/* Presses and clicks land on whatever box is under the finger: let them reach the screen. */
static lv_obj_tree_walk_res_t bubble(lv_obj_t *obj, void *user_data)
{
    lv_obj_set_event_bubble(obj, true);
    return LV_OBJ_TREE_WALK_NEXT;
}

/* Left alone, move on now and then. Runs in LVGL's timer, so it may change the screen itself. */
static void idle_tick(lv_timer_t *t)
{
    if (s_current == SCREEN_SETTINGS && lv_display_get_inactive_time(NULL) >= SETTINGS_IDLE_MS &&
        lv_tick_elaps(s_shown_at) >= SETTINGS_IDLE_MS) {
        screens_show(s_settings_from);
        return;
    }
    const bool demo_status = s_demo && s_current == SCREEN_STATUS; /* in the demo's round */
    if ((!s_live && !s_demo) || (s_current >= SCREEN_DAY_COUNT && !demo_status) || s_dimming) {
        return; /* a state, or a screen from the console: stay */
    }
    if (lv_display_get_inactive_time(NULL) < IDLE_AFTER_TOUCH_MS || lv_tick_elaps(s_shown_at) < IDLE_STEP_MS ||
        audio_state() != AUDIO_IDLE) {
        return;
    }
    screens_step(1);
}

static void dim_exec(void *var, int32_t v)
{
    s_dim = v;
    display_set_dim((uint8_t)v);
}

static void load(screen_id_t id);

/* Move the layout on a step, and show it moved. Runs in LVGL's timer, so it may change the screen. */
static void drift_tick(lv_timer_t *t)
{
    s_drift = (s_drift + 1) % DRIFTS;
    if (s_current == SCREEN_JUST_HEARD && audio_state() != AUDIO_IDLE) {
        s_reload_pending = true; /* not while its recording plays: after */
    } else if (!s_dimming && s_current != SCREEN_DARK) {
        load(s_current); /* the same screen, a few pixels over: a cut */
    }
}

/* The latest bird's recording, whatever's showing (the settings screen plays it to try a volume). */
static bool play_latest(void)
{
    const birdy_latest_t *l = s_live ? s_live->latest : NULL;
    char url[512];
    if (!l || !birdy_recording_url(l->file_name, url, sizeof(url))) {
        return false;
    }
    snprintf(s_playing_file, sizeof(s_playing_file), "%s", l->file_name);
    audio_play(url);
    ESP_LOGI(TAG, "Playing the %s", l->common_name ? l->common_name : "bird");
    return true;
}

static void save_settings(void *unused)
{
    if (s_save) {
        s_save(audio_volume(), night_day_brightness(), s_autoplay, s_theme);
    }
}

/* The play button follows the player: stop while a recording loads or plays, play when it's done.
 * Then whatever waited for it (Birdy's new data, the layout's drift) is shown. */
static void audio_tick(lv_timer_t *t)
{
    const bool busy = audio_state() != AUDIO_IDLE;
    if (busy == s_audio_busy) {
        return;
    }
    s_audio_busy = busy;
    if (!busy) {
        snprintf(s_missing_file, sizeof(s_missing_file), "%s", audio_failed() ? s_playing_file : "");
    }
    if (s_current != SCREEN_JUST_HEARD || s_dimming) {
        return;
    }
    if (!busy && s_reload_pending) {
        s_reload_pending = false;
        load(SCREEN_JUST_HEARD);
        if (s_autoplay_pending) { /* the bird that arrived while the last one played */
            s_autoplay_pending = false;
            play_latest();
        }
    } else {
        screen_just_heard_set_playing(lv_screen_active(), busy, s_missing_file[0] != '\0');
    }
}

/* The demo's mark goes along the bottom: lift what's there on the sample's screens to make room.
 * Their column is the screen's first child, 480 square. Just heard and Today have room already. */
static void make_room(lv_obj_t *scr, screen_id_t id)
{
    lv_obj_t *col = lv_obj_get_child(scr, 0);
    if (id == SCREEN_FACT || id == SCREEN_FACT_BIRD) {
        lv_obj_set_style_pad_bottom(col, 72, 0); /* the fact's body sits at the bottom */
    } else if (id == SCREEN_TOP_FIVE) {
        lv_obj_set_style_pad_row(col, 10, 0); /* centred: the rows a little closer, and up */
        lv_obj_set_style_pad_top(col, 24, 0);
        lv_obj_set_style_pad_bottom(col, 60, 0);
    }
}

/* The colours a screen is built in. The night's are dark whatever the theme: it's the middle of
 * the night, and an AMOLED's dark pixels are off. */
static const birdy_palette_t *palette_for(screen_id_t id)
{
    if (id == SCREEN_NIGHT || id == SCREEN_DARK) {
        return &birdy_palette_dark;
    }
    const bool light = s_theme == THEME_LIGHT || (s_theme == THEME_AUTO && s_daylight);
    return light ? &birdy_palette_light : &birdy_palette_dark;
}

static void load(screen_id_t id)
{
    const uint32_t t0 = esp_log_timestamp();
    birdy = palette_for(id); /* every screen is built from `birdy`: this is the whole theme */
    if (!s_audio_timer) {
        s_audio_timer = lv_timer_create(audio_tick, 100, NULL);
    }
    if (id != SCREEN_JUST_HEARD) {
        s_reload_pending = false;
        s_autoplay_pending = false;
    }
    lv_obj_t *scr = build(id);
    if (s_demo && id < SCREEN_DAY_COUNT) { /* not the garden's own birds, and saying so */
        make_room(scr, id);
        lv_obj_t *mark = birdy_text(scr, BIRDY_TEXT_EYEBROW, birdy->ink_3, "SAMPLE BIRDS");
        lv_obj_align(mark, LV_ALIGN_BOTTOM_MID, 0, -16);
    }
    if (!s_drift_timer) {
        s_drift_timer = lv_timer_create(drift_tick, DRIFT_EVERY_MS, NULL);
    }
    for (uint32_t i = 0; i < lv_obj_get_child_count(scr); i++) {
        lv_obj_t *child = lv_obj_get_child(scr, i);
        lv_obj_set_style_translate_x(child, DRIFT[s_drift][0], 0);
        lv_obj_set_style_translate_y(child, DRIFT[s_drift][1], 0);
    }
    if (id != SCREEN_STATUS || s_demo) { /* no swiping from "joining the Wi-Fi" into sample data */
        lv_obj_tree_walk(scr, bubble, NULL);
        lv_obj_add_event_cb(scr, on_touch, LV_EVENT_PRESSED, NULL);
        lv_obj_add_event_cb(scr, on_touch, LV_EVENT_GESTURE, NULL);
        lv_obj_add_event_cb(scr, on_touch, LV_EVENT_CLICKED, NULL);
        lv_obj_add_event_cb(scr, on_touch, LV_EVENT_LONG_PRESSED, NULL);
    }
    lv_screen_load_anim(scr, LV_SCREEN_LOAD_ANIM_NONE, 0, 0, true);
    ESP_LOGI(TAG, "%s (built in %lu ms)", NAMES[id], (unsigned long)(esp_log_timestamp() - t0));
}

/* The new screen has reached the panel: bring the light back. */
static void on_drawn(lv_event_t *e)
{
    lv_display_remove_event_cb_with_user_data(lv_display_get_default(), on_drawn, NULL);
    ESP_LOGD(TAG, "Drawn while dark, %lu ms after the change began", (unsigned long)(esp_log_timestamp() - s_t0));
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_exec_cb(&a, dim_exec);
    lv_anim_set_values(&a, s_dim, 255);
    lv_anim_set_duration(&a, BIRDY_MOTION_BASE_MS);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_out);
    lv_anim_start(&a);
}

/* Dark: swap the screen, and wait for it to be drawn before lighting it. */
static void on_dark(lv_anim_t *a)
{
    s_dimming = false;
    load(s_current);
    lv_display_add_event_cb(lv_display_get_default(), on_drawn, LV_EVENT_REFR_READY, NULL);
}

void screens_show(screen_id_t id)
{
    if (id >= SCREEN_COUNT) {
        return;
    }
    if (id != SCREEN_JUST_HEARD && id != SCREEN_SETTINGS) {
        audio_stop(); /* swiped away, or bedtime: the recording goes with the bird */
    }
    if (s_current == SCREEN_SETTINGS && id != SCREEN_SETTINGS && s_settings_dirty) {
        s_settings_dirty = false;
        lv_async_call(save_settings, NULL); /* flash, so from LVGL's task, whoever closed it */
    }
    s_current = id;
    s_shown_at = lv_tick_get();
    if (id != SCREEN_MESSAGE) {
        s_preview[0] = '\0'; /* tried and gone */
    }
    lv_obj_t *active = lv_screen_active();
    if (!s_dip || !active || lv_obj_get_child_count(active) == 0) {
        load(id); /* a cut, or the first screen, while the panel is still dark */
        return;
    }
    if (s_dimming) {
        return; /* already on the way down: it will show s_current */
    }
    /* From wherever the light is, even part way up from the last change. */
    lv_anim_delete(NULL, dim_exec);
    lv_display_remove_event_cb_with_user_data(lv_display_get_default(), on_drawn, NULL);
    s_dimming = true;
    s_t0 = esp_log_timestamp();
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_exec_cb(&a, dim_exec);
    lv_anim_set_values(&a, s_dim, 0);
    lv_anim_set_duration(&a, LV_MAX(1, BIRDY_MOTION_FAST_MS * s_dim / 255));
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in);
    lv_anim_set_completed_cb(&a, on_dark);
    lv_anim_start(&a);
}

void screens_sleep(void)
{
    s_asleep = true;
    screens_show(SCREEN_DARK);
}

void screens_show_night(const char *now, const char *wake)
{
    s_asleep = true;
    snprintf(s_night_now, sizeof(s_night_now), "%s", now ? now : "");
    snprintf(s_night_wake, sizeof(s_night_wake), "%s", wake ? wake : "");
    screens_show(SCREEN_NIGHT);
}

/* Where the day starts: the message, until it's been seen, then Just heard. */
static screen_id_t first_screen(void)
{
    return !s_live ? SCREEN_STATUS : s_message[0] ? SCREEN_MESSAGE : SCREEN_JUST_HEARD;
}

void screens_wake(void)
{
    s_asleep = false;
    screens_show(first_screen());
}

void screens_preview_message(const char *message)
{
    snprintf(s_preview, sizeof(s_preview), "%s", message ? message : "");
    screens_show(SCREEN_MESSAGE);
}

void screens_set_message(const char *message, void (*seen)(void))
{
    snprintf(s_message, sizeof(s_message), "%s", message ? message : "");
    s_message_seen = seen;
}

bool screens_asleep(void)
{
    return s_asleep;
}

void screens_set_dip(bool dip)
{
    s_dip = dip;
}

void screens_set_sample(bool sample)
{
    s_sample = sample;
    if (s_current < SCREEN_DAY_COUNT || s_current == SCREEN_OUT_OF_REACH) {
        load(s_current);
    }
}

bool screens_get_dip(void)
{
    return s_dip;
}

const char *screens_name(screen_id_t id)
{
    return id < SCREEN_COUNT ? NAMES[id] : "";
}

screen_id_t screens_current(void)
{
    return s_current;
}

/* Whether a swipe stops at this day screen. With Birdy's data, the facts are one screen that moves
 * on to the next fact each time it's shown, and only if Birdy has facts. */
static bool in_swipe(screen_id_t id)
{
    if (!s_live) {
        return true;
    }
    if (id == SCREEN_FACT_BIRD) {
        return false;
    }
    return id != SCREEN_FACT || s_live->fact_n > 0;
}

void screens_step(int step)
{
    if (s_demo) { /* the sample's screens, then what to put on the card */
        static const screen_id_t ROUND[] = {SCREEN_JUST_HEARD, SCREEN_TODAY,     SCREEN_TOP_FIVE,
                                            SCREEN_FACT,       SCREEN_FACT_BIRD, SCREEN_STATUS};
        const int n = sizeof(ROUND) / sizeof(ROUND[0]);
        int i = 0;
        while (i < n && ROUND[i] != s_current) {
            i++;
        }
        screens_show(ROUND[((i < n ? i : 0) + step + n) % n]);
        return;
    }
    int at = s_current < SCREEN_DAY_COUNT ? s_current : 0;
    for (int i = 0; i < SCREEN_DAY_COUNT; i++) {
        at = (at + step + SCREEN_DAY_COUNT) % SCREEN_DAY_COUNT;
        if (in_swipe(at)) {
            break;
        }
    }
    if (at == SCREEN_FACT && s_live) {
        s_fact++;
    }
    screens_show((screen_id_t)at);
}

/* A notable bird not shown for yet ("First this week"), while nobody's using the screen. */
static bool notable_news(const birdy_live_t *live)
{
    const birdy_latest_t *l = live->latest;
    if (!l || !l->notable || live->unreachable_since) {
        return false;
    }
    char key[sizeof(s_notable)];
    snprintf(key, sizeof(key), "%s %s", l->common_name ? l->common_name : "", l->time ? l->time : "");
    if (!strcmp(key, s_notable)) {
        return false;
    }
    const bool first = !s_notable[0];
    strcpy(s_notable, key);
    return !first && s_current < SCREEN_DAY_COUNT && lv_display_get_inactive_time(NULL) >= IDLE_AFTER_TOUCH_MS;
}

/* A bird with a recording not seen before: not the one already there when the data first came. */
static bool new_recording(const birdy_live_t *live)
{
    const char *file = live->latest ? live->latest->file_name : NULL;
    if (!file || !strcmp(file, s_heard_file)) {
        return false;
    }
    const bool first = !s_heard_file[0];
    snprintf(s_heard_file, sizeof(s_heard_file), "%s", file);
    return !first;
}

void screens_set_live(const birdy_live_t *live)
{
    const bool first = !s_live;
    s_live = live;
    const bool news = notable_news(live);
    /* Autoplay: on Just heard, every new bird; elsewhere only when nobody's using the screen, and
     * then it moves to Just heard to play it. Never asleep, nor when Birdy can't be reached. */
    const bool heard = new_recording(live) && s_autoplay && !first && !s_asleep && !live->unreachable_since;
    const bool idle = lv_display_get_inactive_time(NULL) >= IDLE_AFTER_TOUCH_MS;
    const bool fetch = heard && s_current < SCREEN_DAY_COUNT && s_current != SCREEN_JUST_HEARD && idle;
    if (first) {
        ESP_LOGI(TAG, "Birdy's data has arrived");
        lv_timer_create(idle_tick, 1000, NULL);
        screens_show(first_screen());
    } else if ((news || fetch) && s_current != SCREEN_JUST_HEARD) {
        if (news) {
            ESP_LOGI(TAG, "A notable bird: %s", s_notable);
        }
        screens_show(SCREEN_JUST_HEARD);
        if (heard) {
            play_latest();
        }
    } else if (s_current < SCREEN_DAY_COUNT || s_current == SCREEN_OUT_OF_REACH) {
        if (s_current == SCREEN_JUST_HEARD && audio_state() != AUDIO_IDLE) {
            s_reload_pending = true; /* not a new bird under the one being played: after it */
            s_autoplay_pending = s_autoplay_pending || heard;
        } else if (!s_dimming) {
            load(s_current); /* the same screen, up to date: a cut, even when changes dip */
            if (heard && s_current == SCREEN_JUST_HEARD) {
                play_latest();
            }
        }
    }
}

void screens_set_settings(bool autoplay, birdy_theme_t theme,
                          void (*save)(int volume, int brightness, bool autoplay, birdy_theme_t theme))
{
    s_autoplay = autoplay;
    s_theme = theme <= THEME_DARK ? theme : THEME_AUTO;
    s_save = save;
}

/* The screen showing, again, in the colours it should have now: a cut. Not over a recording. */
static void recolour(void *unused)
{
    if (s_current == SCREEN_NIGHT || s_current == SCREEN_DARK || s_dimming ||
        (palette_for(s_current) == birdy && s_current != SCREEN_SETTINGS)) {
        return; /* the settings screen is rebuilt anyway, to show the theme chosen */
    }
    if (s_current == SCREEN_JUST_HEARD && audio_state() != AUDIO_IDLE) {
        s_reload_pending = true;
        return;
    }
    load(s_current);
}

void screens_set_theme(birdy_theme_t theme)
{
    s_theme = theme <= THEME_DARK ? theme : THEME_AUTO;
    lv_async_call(recolour, NULL);
}

birdy_theme_t screens_theme(void)
{
    return s_theme;
}

void screens_setting_theme(birdy_theme_t theme)
{
    s_settings_dirty = true;
    screens_set_theme(theme); /* on LVGL's next cycle: never inside the tap's own event */
}

void screens_set_daylight(bool day)
{
    if (day != s_daylight) {
        s_daylight = day;
        recolour(NULL); /* from night.c's tick, a timer: no event to be inside */
    }
}

int screens_setting_step(setting_t which, int dir)
{
    s_settings_dirty = true;
    if (which == SETTING_VOLUME) {
        const int v = LV_CLAMP(0, (audio_volume() + 5) / 10 * 10 + dir * 10, 100);
        audio_set_volume(v);
        if (audio_state() == AUDIO_IDLE) {
            play_latest(); /* to hear it at the new level; one playing just changes level */
        }
        return v;
    }
    const int b = LV_CLAMP(20, (night_day_brightness() + 5) / 10 * 10 + dir * 10, 100);
    night_set_day_brightness(b);
    return b;
}

void screens_setting_autoplay(bool on)
{
    s_settings_dirty = true;
    s_autoplay = on;
}

void screens_settings_done(void)
{
    later(GO_BACK);
}

bool screens_playing(void)
{
    return audio_state() != AUDIO_IDLE;
}

bool screens_recording_missing(const char *file)
{
    /* The sample bird's recording isn't on the display: its play button is faded */
    return file && (!s_live || (s_missing_file[0] && !strcmp(file, s_missing_file)));
}

void screens_start_demo(void)
{
    s_demo = true;
    lv_timer_create(idle_tick, 1000, NULL);
    screens_show(s_message[0] ? SCREEN_MESSAGE : SCREEN_STATUS);
}

const char *screens_play_tapped(void)
{
    if (audio_state() != AUDIO_IDLE) {
        audio_stop();
        return "Stopped";
    }
    if (s_current != SCREEN_JUST_HEARD || !play_latest()) {
        return "No recording to play";
    }
    static char said[96];
    snprintf(said, sizeof(said), "Playing the %s",
             s_live->latest->common_name ? s_live->latest->common_name : "bird");
    return said;
}

void screens_set_status(const char *eyebrow, const char *title, const char *detail)
{
    const char *parts[3] = {eyebrow, title, detail};
    bool changed = false; /* only when it says something new, so the console can show other screens */
    for (int i = 0; i < 3; i++) {
        char part[sizeof(s_status[i])];
        snprintf(part, sizeof(part), "%s", parts[i] ? parts[i] : "");
        if (strcmp(part, s_status[i]) != 0) {
            strcpy(s_status[i], part);
            changed = true;
        }
    }
    if (changed && !s_live && !s_demo) {
        screens_show(SCREEN_STATUS);
    }
}
