/* Birdy Display: a desk screen for what Birdy has heard. */
#include <stdio.h>

#include "audio.h"
#include "birdy.h"
#include "devconsole.h"
#include "display.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "net.h"
#include "night.h"
#include "nvs_flash.h"
#include "orientation.h"
#include "settings.h"
#include "ui/screens.h"

static const char *TAG = "birdy";

#define BRIGHTNESS_DEFAULT 70 /* percent; kind to the AMOLED */
#define VOLUME_DEFAULT 70     /* percent */

/* What the settings screen changed, kept for next time. Called in LVGL's task (internal stack). */
static void save_levels(int volume, int brightness, bool autoplay, birdy_theme_t theme)
{
    static const char *THEMES[] = {"auto", "light", "dark"};
    settings_set_level("volume", volume);
    settings_set_level("brightness", brightness);
    settings_set_level("autoplay", autoplay);
    settings_set_level("theme", theme);
    ESP_LOGI(TAG, "Saved: volume %d, brightness %d, autoplay %s, theme %s", volume, brightness,
             autoplay ? "on" : "off", THEMES[theme]);
}

static void nvs_start(void)
{
    esp_err_t err = nvs_flash_init();
    if (err == ESP_ERR_NVS_NO_FREE_PAGES || err == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_LOGW(TAG, "NVS was full or from a newer version: starting it afresh");
        ESP_ERROR_CHECK(nvs_flash_erase());
        err = nvs_flash_init();
    }
    ESP_ERROR_CHECK(err);
}

/* The first screen: how far setting up has got. With nothing to join yet, the sample birds are
 * shown meanwhile (`demo`), and the screen says so. */
static void show_start(settings_card_t card, bool demo)
{
    const settings_t *s = settings_get();
    char detail[320];
    const char *meanwhile = demo ? " Until then, the birds on the other screens are a sample." : "";
    if (card == SETTINGS_CARD_MISTAKE) {
        snprintf(detail, sizeof(detail), "%s Fix it on a computer and put the card back.", settings_mistake());
        screens_set_status("SET UP", "The settings card needs a fix", detail);
    } else if (s->demo) {
        snprintf(detail, sizeof(detail), "These birds are a sample. To see your own, change \"demo\" to false%s in "
                 SETTINGS_FILE " on the microSD card, on a computer, and put the card back.",
                 settings_have_wifi() ? "" : " and add your Wi-Fi");
        screens_set_status("SET UP", "Demo mode is on", detail);
    } else if (settings_have_wifi()) {
        snprintf(detail, sizeof(detail), "Connecting to \u201c%s\u201d.", s->wifi_name);
        screens_set_status("WI-FI", "Joining the Wi-Fi\u2026", detail);
    } else if (card == SETTINGS_CARD_TEMPLATE) {
        snprintf(detail, sizeof(detail), "The microSD card now has a file called " SETTINGS_FILE ". Take the "
                 "card out, fill the file in on a computer and put the card back.%s", meanwhile);
        screens_set_status("SET UP", "Fill in the settings card", detail);
    } else if (card == SETTINGS_CARD_READ) {
        snprintf(detail, sizeof(detail), "Add the Wi-Fi's name and password to " SETTINGS_FILE " on the microSD "
                 "card, on a computer, and put the card back.%s", meanwhile);
        screens_set_status("SET UP", "No Wi-Fi on the card", detail);
    } else {
        snprintf(detail, sizeof(detail), "Put a microSD card in the slot on the side. The display will make a "
                 "settings file on it to fill in on a computer.%s", meanwhile);
        screens_set_status("SET UP", "Put in the settings card", detail);
    }
}

void app_main(void)
{
    nvs_start();
    /* Read which way up it is first, so the first frame is already the right way round. */
    lv_display_rotation_t rotation = orientation_init();
    ESP_ERROR_CHECK(display_start(rotation));
    const settings_card_t card = settings_init();

    const int brightness = settings_get_level("brightness", BRIGHTNESS_DEFAULT);
    /* Nothing to join, as it comes out of the box, or the card asks for the demo: the sample birds
     * until the card says otherwise. */
    const bool demo = card != SETTINGS_CARD_MISTAKE && (settings_get()->demo || !settings_have_wifi());
    lv_lock();
    screens_set_message(settings_get()->message);
    screens_set_settings(settings_get_level("autoplay", 0), settings_get_level("theme", THEME_AUTO), save_levels);
    show_start(card, demo);
    if (demo) {
        screens_start_demo(); /* the message first, if there is one */
    }
    lv_unlock();

    vTaskDelay(pdMS_TO_TICKS(200)); /* let the first frame reach the panel before lighting it */
    display_set_brightness(brightness);
    ESP_LOGI(TAG, "Showing the first screen at %d degrees (last restart: %s)", rotation * 90,
             devconsole_reset_reason());

    const settings_t *s = settings_get();
    night_start(s->bedtime, brightness); /* before reading Birdy, which sets its clock */
    orientation_start();
    audio_set_volume(settings_get_level("volume", VOLUME_DEFAULT));
    audio_start(); /* the play button's player: nothing set up until the first recording */
    devconsole_start();

    if (card != SETTINGS_CARD_MISTAKE && !demo) {
        net_start(s->wifi_name, s->wifi_password);
        birdy_start(s->birdy, s->wifi_name);
    }

    /* While a setup screen or the sample birds are up (no card, the file to fill in or fix, the
     * Wi-Fi or Birdy not found), watch for the card coming back changed and start again with it, so
     * nobody has to know to unplug the display. Once Birdy's data is showing, a changed card waits
     * for a restart. */
    while (true) {
        vTaskDelay(pdMS_TO_TICKS(3000));
        birdy_remember(); /* Birdy's last address, saved from here: this task's stack is internal RAM */
        lv_lock();
        const bool setting_up = demo || screens_current() == SCREEN_STATUS;
        lv_unlock();
        if (setting_up && settings_card_changed()) {
            ESP_LOGI(TAG, "The settings card has changed: starting again with it");
            vTaskDelay(pdMS_TO_TICKS(100)); /* let the log out */
            esp_restart();
        }
    }
}
