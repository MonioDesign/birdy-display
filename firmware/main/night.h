/* Night and day: the clock, and how the screen changes through the day.
 *
 * The clock is Birdy's. Each answer from /api/today brings the time in its HTTP Date header (UTC, to
 * the second) and Birdy's own local time (`date`, `soFar.cutoff`), so the display keeps the garden's
 * time, summer time included, with no time zone to set and no time server to reach. Until Birdy
 * first answers it doesn't know the time, and stays as it is by day.
 *
 * By day the screen is as bright as set. From dusk (half an hour after Birdy's sunset) it's dimmer,
 * and with the Auto theme it turns from Birdy's light colours to its dark ones.
 * At bedtime (the card's "bedtime", 22:30 unless it says otherwise) it goes dark until the dawn
 * chorus: Birdy's usual start against sunrise, with today's sunrise. Touched in the dark, it shows
 * the night screen, dim, for 30 s. */
#pragma once

#include <stdbool.h>
#include <time.h>

/* Start keeping time, with the bedtime ("22:30", or "" for the default) and the daytime
 * brightness. Call once, after display_start() and before anything reads the clock. */
void night_start(const char *bedtime, int day_percent);
/* The daytime brightness, from the settings screen: shown at once by day; evening is no brighter. */
void night_set_day_brightness(int percent);
int night_day_brightness(void);

/* From each answer of /api/today: when Birdy answered (UTC, 0 if it didn't say) and its local
 * date and time ("2026-12-21", "15:12"). Call with the LVGL lock held. */
void night_set_clock(time_t utc, const char *date, const char *hhmm);

/* Today's sunset and when the dawn chorus usually starts, in minutes after midnight; -1 keeps the
 * last known. Call with the LVGL lock held. */
void night_set_sun(int sunset_min, int chorus_min);

/* For the console: the clock, the time of day and when it next changes. */
void night_print_status(void);

/* For trying the night out: carry on as if it were `hhmm` ("23:10") now, or with NULL, the real
 * time again. False if the clock isn't known yet or `hhmm` isn't a time. */
bool night_pretend(const char *hhmm);
