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
 * The card is read as it is: a value left as "" is blank. Without a card, the display keeps what it
 * last read. A file that isn't right is reported on screen. */
#pragma once

#include <stdbool.h>

#define SETTINGS_FILE "birdy-display.json"

typedef struct {
    char wifi_name[33];      /* the SSID: up to 32 bytes */
    char wifi_password[65];
    char birdy[128];         /* "http://birdnetpi.local:3001", no trailing slash */
    char message[400];       /* from whoever gave the display, shown once until tapped, or empty */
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
/* While setting up: whether the card in the slot holds something other than what was last read,
 * as when it comes back with the file filled in, or goes in for the first time. A card taken out
 * isn't a change: it's on its way to a computer. Mounts the card for a moment each time. */
bool settings_card_changed(void);
/* Whether the card's message is still to be seen: there is one, and it isn't the one last tapped. */
bool settings_message_pending(void);
/* The message has been tapped: don't show it again (unless the card's message changes). */
void settings_message_seen(void);
/* Another Wi-Fi without a card reader (the console's `wifi`): saved as if read from a card, to join
 * from the next start. A card in the slot still wins at power-on. NULL, or what's wrong. */
const char *settings_set_wifi(const char *name, const char *password);
/* A level set on the display's own settings screen (volume, brightness, autoplay), not the card:
 * `fallback` until one is saved. Saving writes flash: not from a task with its stack in PSRAM. */
int settings_get_level(const char *key, int fallback);
void settings_set_level(const char *key, int value);
/* What's wrong with the file on the card, as a sentence for the screen, or NULL. */
const char *settings_mistake(void);
