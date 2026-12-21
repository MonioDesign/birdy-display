/* Moving between the screens: by swipe through the day screens, or by name from the console. */
#include <string.h>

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

static screen_id_t s_current = SCREEN_JUST_HEARD;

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

void screens_show(screen_id_t id)
{
    if (id >= SCREEN_COUNT) {
        return;
    }
    const int64_t t0 = esp_log_timestamp();
    lv_obj_t *scr = build(id);
    lv_obj_add_event_cb(scr, on_gesture, LV_EVENT_GESTURE, NULL);
    const bool first = lv_screen_active() == NULL || lv_obj_get_child_count(lv_screen_active()) == 0;
    lv_screen_load_anim(scr, LV_SCREEN_LOAD_ANIM_FADE_IN, first ? 0 : BIRDY_MOTION_BASE_MS, 0, true);
    s_current = id;
    ESP_LOGI(TAG, "%s (built in %ld ms)", NAMES[id], (long)(esp_log_timestamp() - t0));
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
