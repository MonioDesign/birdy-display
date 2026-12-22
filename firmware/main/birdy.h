/* Reading Birdy over the home Wi-Fi, and handing what it says to the screens.
 *
 * /api/today every 30 s (which also sets the clock and says when the dawn chorus starts: night.c),
 * /api/insights every 15 minutes, /api/series/days once a day for the sunset, and each bird's photo
 * once (Birdy's /api/images gives a Wikipedia thumbnail, fetched over HTTPS). GET requests only, and gently
 * (CLAUDE.md, ground rules). Anything missing from an older Birdy is left out, never an error; when
 * Birdy stops answering, the last good data stays, with the time it was last reached. */
#pragma once

#include <stdbool.h>
#include <stddef.h>

/* Start reading Birdy at `base_url` ("http://birdnetpi.local:3001") once the Wi-Fi is up, with
 * `wifi_name` for what the screen says while it joins. Until the first data, the status screen
 * says how far it has got. */
void birdy_start(const char *base_url, const char *wifi_name);
/* Save the address Birdy's name last had, if it has changed, for when the name goes unanswered.
 * Writes to flash, which a task with its stack in PSRAM (Birdy's) mustn't: main's loop calls it. */
void birdy_remember(void);
/* Where Birdy serves BirdNET's recording `file` (the latest bird's `fileName`). Call with the LVGL
 * lock held, as Birdy's address changes under it. False before Birdy is found. */
bool birdy_recording_url(const char *file, char *out, size_t len);
/* GET `url` into a buffer in PSRAM, up to `max` bytes: the HTTP status, with *buf (free() it) and
 * *len on 200; -1 when the request fails. Any task can use it. */
int birdy_get(const char *url, char **buf, size_t *len, size_t max, int timeout_ms);
/* For the settings screen: the Wi-Fi ("Wi-Fi connected, 192.168.1.20") and Birdy ("Birdy at
 * http://birdnetpi.local:3001, reached 12 s ago"), never the Wi-Fi's name. */
void birdy_describe(char *wifi, size_t wifi_len, char *birdy, size_t birdy_len);
/* For the console: what it last heard from Birdy, and when. */
void birdy_print_status(void);
