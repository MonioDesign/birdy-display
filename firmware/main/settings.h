/* The display's settings: the home Wi-Fi and Birdy's address. Kept in NVS; nothing site-specific is
 * ever in the firmware or the repo (CLAUDE.md, ground rules).
 *
 * They come from a microSD card: at power-on, if a card holds birdy-display.json, its values are
 * saved and used, and the card can then come out. A card without the file gets a template to fill
 * in on a computer:
 *
 *     {
 *       "wifi": { "name": "Home", "password": "secret" },
 *       "birdy": "http://birdnetpi.local:3001",
 *       "bedtime": "22:30"
 *     }
 *
 * A value left as "" keeps the one saved before. A file that isn't right is reported on screen. */
#pragma once

#include <stdbool.h>

#define SETTINGS_FILE "birdy-display.json"

typedef struct {
    char wifi_name[33];      /* the SSID: up to 32 bytes */
    char wifi_password[65];
    char birdy[128];         /* "http://birdnetpi.local:3001", no trailing slash */
    char message[200];       /* a note for the first screen, or empty */
    char bedtime[6];         /* when the screen goes dark, "22:30"; empty for the default */
} settings_t;

typedef enum {
    SETTINGS_CARD_NONE,      /* no card, or one that won't mount */
    SETTINGS_CARD_READ,      /* read the file and saved it */
    SETTINGS_CARD_TEMPLATE,  /* the card had no file: wrote a template to fill in */
    SETTINGS_CARD_MISTAKE,   /* the file isn't right: settings_mistake() says how */
} settings_card_t;

/* Load the saved settings, then read the card if there is one. Needs NVS initialised. */
settings_card_t settings_init(void);
const settings_t *settings_get(void);
bool settings_have_wifi(void);
/* What's wrong with the file on the card, as a sentence for the screen, or NULL. */
const char *settings_mistake(void);
