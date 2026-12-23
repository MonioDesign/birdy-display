#include "night.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/time.h>

#include "display.h"
#include "esp_log.h"
#include "lvgl.h"
#include "ui/screens.h"

static const char *TAG = "night";

#define DAY_MIN (24 * 60)
#define BEDTIME_DEFAULT_MIN (22 * 60 + 30)
#define WAKE_DEFAULT_MIN (6 * 60 + 30) /* until Birdy says when the chorus starts */
#define DUSK_AFTER_SUNSET_MIN 30       /* civil dusk, near enough: the garden has gone quiet */
#define EVENING_PERCENT 40             /* from dusk to bedtime */
#define NIGHT_PERCENT 25               /* the night screen, touched in the dark */
#define NIGHT_SCREEN_MS 30000          /* ...for this long after the last touch */
#define FADE_MS 3000                   /* into the evening and up in the morning: slowly */
#define NIGHT_FADE_MS 300              /* the night screen coming up */

typedef enum { PHASE_UNKNOWN, PHASE_DAY, PHASE_EVENING, PHASE_NIGHT } phase_t;
static const char *PHASE_NAMES[] = {"not known yet", "day", "evening", "night"};

/* Changed with the LVGL lock held: by Birdy's task, the console and the tick (a timer in LVGL). */
static bool s_known;        /* the clock has been set from Birdy */
static int32_t s_offset_s;  /* local time minus UTC, to the quarter hour */
static int32_t s_pretend_s; /* the console's pretend time, as a shift from the real one */
static int s_sunset_min = -1;
static int s_chorus_min = -1;
static int s_bedtime_min = BEDTIME_DEFAULT_MIN;
static int s_day_percent;
static int s_target = -1; /* the brightness on its way, so the fade starts only once */
static phase_t s_phase;
static char s_shown[6]; /* the time on the night screen: it's rebuilt when the minute changes */
static int s_level;     /* the fade's variable (the panel keeps the real level) */

/* "22:30" as minutes after midnight, or -1. */
static int minutes_of(const char *hhmm)
{
    int h, m;
    char extra;
    if (!hhmm || sscanf(hhmm, "%d:%d%c", &h, &m, &extra) != 2 || h < 0 || h > 23 || m < 0 || m > 59) {
        return -1;
    }
    return h * 60 + m;
}

static void hhmm_of(char out[6], int min)
{
    min = ((min % DAY_MIN) + DAY_MIN) % DAY_MIN;
    snprintf(out, 6, "%02d:%02d", min / 60, min % 60);
}

static bool local_now(struct tm *tm)
{
    if (!s_known) {
        return false;
    }
    const time_t t = time(NULL) + s_offset_s + s_pretend_s;
    gmtime_r(&t, tm);
    return true;
}

static int wake_min(void)
{
    return s_chorus_min >= 0 ? s_chorus_min : WAKE_DEFAULT_MIN;
}

static int dusk_min(void)
{
    return s_sunset_min >= 0 ? (s_sunset_min + DUSK_AFTER_SUNSET_MIN) % DAY_MIN : -1;
}

/* Counted from waking, so a bedtime after midnight works too: day, then evening, then night. */
static phase_t phase_at(int now)
{
    const int wake = wake_min();
    const int since_wake = (now - wake + DAY_MIN) % DAY_MIN;
    const int bed = (s_bedtime_min - wake + DAY_MIN) % DAY_MIN;
    if (bed > 0 && since_wake >= bed) {
        return PHASE_NIGHT;
    }
    const int dusk = dusk_min();
    if (dusk >= 0 && since_wake >= (dusk - wake + DAY_MIN) % DAY_MIN) {
        return PHASE_EVENING;
    }
    return PHASE_DAY;
}

/* ---- Brightness: only the panel's level changes, so a fade costs no redrawing ---- */

static void level_exec(void *var, int32_t v)
{
    display_set_brightness((int)v);
}

static void fade_to(int percent, uint32_t ms)
{
    if (percent == s_target) {
        return;
    }
    s_target = percent;
    lv_anim_delete(&s_level, level_exec);
    const int from = display_get_brightness();
    if (ms == 0 || from == percent) {
        display_set_brightness(percent);
        return;
    }
    lv_anim_t a;
    lv_anim_init(&a);
    lv_anim_set_var(&a, &s_level);
    lv_anim_set_exec_cb(&a, level_exec);
    lv_anim_set_values(&a, from, percent);
    lv_anim_set_duration(&a, ms);
    lv_anim_set_path_cb(&a, lv_anim_path_ease_in_out);
    lv_anim_start(&a);
}

/* ---- The tick: a timer in LVGL, so it may change the screen itself ---- */

static void tick(lv_timer_t *t)
{
    struct tm tm;
    if (!local_now(&tm)) {
        return;
    }
    const phase_t p = phase_at(tm.tm_hour * 60 + tm.tm_min);
    if (p != s_phase) {
        ESP_LOGI(TAG, "%02d:%02d: %s", tm.tm_hour, tm.tm_min, PHASE_NAMES[p]);
        s_phase = p;
    }
    screens_set_daylight(p == PHASE_DAY); /* the Auto theme: light by day, dark from dusk */

    if (p != PHASE_NIGHT) {
        if (screens_asleep()) { /* morning: up from dark, onto the day's screens */
            fade_to(0, 0);
            screens_wake();
        }
        fade_to(p == PHASE_DAY ? s_day_percent : LV_MIN(EVENING_PERCENT, s_day_percent), FADE_MS);
        return;
    }

    if (lv_display_get_inactive_time(NULL) >= NIGHT_SCREEN_MS) {
        if (screens_current() != SCREEN_DARK) {
            fade_to(0, 0); /* dark first, so nothing lit is seen going */
            screens_sleep();
        }
        return;
    }
    /* Touched: the night screen, with the time as it changes */
    char now[6];
    hhmm_of(now, tm.tm_hour * 60 + tm.tm_min);
    if (screens_current() != SCREEN_NIGHT || strcmp(now, s_shown) != 0) {
        char wake[6];
        hhmm_of(wake, wake_min());
        strcpy(s_shown, now);
        screens_show_night(now, wake);
    }
    fade_to(NIGHT_PERCENT, NIGHT_FADE_MS);
}

/* ---- From Birdy ---- */

void night_set_clock(time_t utc, const char *date, const char *hhmm)
{
    struct tm tm = {0};
    const int min = minutes_of(hhmm);
    if (!date || min < 0 || sscanf(date, "%d-%d-%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday) != 3) {
        return;
    }
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    tm.tm_hour = min / 60;
    tm.tm_min = min % 60;
    const time_t local = mktime(&tm); /* Birdy's local time as if it were UTC (TZ is UTC) */
    if (local == (time_t)-1) {
        return;
    }
    /* The device's own clock runs in UTC, set from Birdy's Date header; without one, from Birdy's
     * local time, once, and the offset is then nought. */
    if (utc > 0 ? llabs((long long)(time(NULL) - utc)) > 2 : !s_known) {
        settimeofday(&(struct timeval){.tv_sec = utc > 0 ? utc : local}, NULL);
    }
    /* Birdy's time has no seconds and took a moment to arrive: to the nearest quarter hour */
    const int32_t offset = (int32_t)lround((double)(local - time(NULL)) / 900.0) * 900;
    if (!s_known || offset != s_offset_s) {
        ESP_LOGI(TAG, "The clock is Birdy's: UTC%+ld:%02ld", (long)(offset / 3600), (long)(labs(offset) % 3600 / 60));
    }
    s_offset_s = offset;
    s_known = true;
}

void night_set_sun(int sunset_min, int chorus_min)
{
    char a[6], b[6];
    if (sunset_min >= 0 && sunset_min != s_sunset_min) {
        s_sunset_min = sunset_min % DAY_MIN;
        hhmm_of(a, s_sunset_min);
        hhmm_of(b, dusk_min());
        ESP_LOGI(TAG, "Sunset %s: dimmer from %s", a, b);
    }
    if (chorus_min >= 0 && chorus_min != s_chorus_min) {
        s_chorus_min = chorus_min % DAY_MIN;
        hhmm_of(a, s_chorus_min);
        ESP_LOGI(TAG, "The dawn chorus starts about %s", a);
    }
}

/* ---- Starting, and the console ---- */

void night_start(const char *bedtime, int day_percent)
{
    setenv("TZ", "UTC0", 1); /* the clock runs in UTC; local time is Birdy's offset from it */
    tzset();
    const int bed = minutes_of(bedtime);
    s_bedtime_min = bed >= 0 ? bed : BEDTIME_DEFAULT_MIN;
    s_day_percent = day_percent;
    s_target = day_percent;
    char at[6];
    hhmm_of(at, s_bedtime_min);
    ESP_LOGI(TAG, "Bedtime %s", at);
    lv_lock();
    lv_timer_create(tick, 200, NULL); /* often enough that a touch in the dark answers at once */
    lv_unlock();
}

void night_set_day_brightness(int percent)
{
    s_day_percent = percent;
    if (s_phase == PHASE_DAY || s_phase == PHASE_EVENING) {
        fade_to(s_phase == PHASE_DAY ? percent : LV_MIN(EVENING_PERCENT, percent), 150); /* not 3 s */
    } else if (s_phase != PHASE_NIGHT) {
        display_set_brightness(percent); /* no clock yet */
    }
}

int night_day_brightness(void)
{
    return s_day_percent;
}

bool night_pretend(const char *hhmm)
{
    bool ok = true;
    lv_lock();
    if (!hhmm) {
        s_pretend_s = 0;
    } else {
        const int want = minutes_of(hhmm);
        struct tm tm;
        s_pretend_s = 0;
        ok = want >= 0 && local_now(&tm);
        if (ok) {
            s_pretend_s = (want - (tm.tm_hour * 60 + tm.tm_min)) * 60 - tm.tm_sec;
        }
    }
    lv_unlock();
    return ok;
}

void night_print_status(void)
{
    lv_lock();
    struct tm tm;
    phase_t phase = PHASE_UNKNOWN;
    if (!local_now(&tm)) {
        printf("Clock: not known yet (it comes from Birdy)\n");
    } else {
        phase = phase_at(tm.tm_hour * 60 + tm.tm_min); /* now, not at the last tick */
        printf("Clock: %02d:%02d%s, Birdy's (UTC%+ld:%02ld)\n", tm.tm_hour, tm.tm_min,
               s_pretend_s ? " (pretending)" : "", (long)(s_offset_s / 3600), (long)(labs(s_offset_s) % 3600 / 60));
    }
    char dusk[6] = "--:--", bed[6], wake[6];
    if (dusk_min() >= 0) {
        hhmm_of(dusk, dusk_min());
    }
    hhmm_of(bed, s_bedtime_min);
    hhmm_of(wake, wake_min());
    printf("Now %s: dimmer from %s%s, dark at %s, waking at %s%s\n", PHASE_NAMES[phase], dusk,
           s_sunset_min < 0 ? " (no sunset from Birdy)" : "", bed, wake,
           s_chorus_min < 0 ? " (no dawn chorus from Birdy yet)" : " with the dawn chorus");
    printf("Brightness %d%%%s\n", display_get_brightness(), screens_asleep() ? ", asleep" : "");
    lv_unlock();
}
