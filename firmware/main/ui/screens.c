/* Moving between the screens: by swipe through the day screens, or by name from the console.
 *
 * A change of screen is a straight cut, or (`transition dip` in the console) a dip through black:
 * the panel dims (Birdy's fast motion), the new screen is drawn while it's dark, and it comes back
 * up (base motion). Only the panel's brightness changes, so the dip is smooth; a cross-fade in
 * LVGL redraws all 480 x 480 for every step, which this panel's link and the software rotation
 * can't do quickly enough. */
#include <string.h>

#include "display.h"
#include "esp_log.h"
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
};

static screen_id_t s_current = SCREEN_JUST_HEARD; /* showing, or about to be */
static bool s_dip;                                 /* dip through black, rather than cut */
static bool s_dimming;                             /* dimming down, to show s_current */
static uint32_t s_t0;                              /* when the change began, for the log */
static int32_t s_dim = 255;                        /* where the dip has got to */

static lv_obj_t *build(screen_id_t id)
{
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
        return screen_night_create(sample_night());
    default:
        return NULL;
    }
}

static void on_gesture(lv_event_t *e)
{
    const lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
    if (dir == LV_DIR_LEFT) {
        screens_step(1);
    } else if (dir == LV_DIR_RIGHT) {
        screens_step(-1);
    }
}

static void dim_exec(void *var, int32_t v)
{
    s_dim = v;
    display_set_dim((uint8_t)v);
}

static void load(screen_id_t id)
{
    const uint32_t t0 = esp_log_timestamp();
    lv_obj_t *scr = build(id);
    lv_obj_add_event_cb(scr, on_gesture, LV_EVENT_GESTURE, NULL);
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
    s_current = id;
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

void screens_set_dip(bool dip)
{
    s_dip = dip;
}

bool screens_get_dip(void)
{
    return s_dip;
}

bool screens_show_named(const char *name)
{
    for (int i = 0; i < SCREEN_COUNT; i++) {
        if (strcmp(name, NAMES[i]) == 0) {
            screens_show(i);
            return true;
        }
    }
    return false;
}

const char *screens_name(screen_id_t id)
{
    return id < SCREEN_COUNT ? NAMES[id] : "";
}

screen_id_t screens_current(void)
{
    return s_current;
}

void screens_step(int step)
{
    const int at = s_current < SCREEN_DAY_COUNT ? s_current : 0;
    screens_show((screen_id_t)((at + step + SCREEN_DAY_COUNT) % SCREEN_DAY_COUNT));
}
