/* Birdy Display: a desk screen for what Birdy has heard. */
#include <stdio.h>

#include "birdy.h"
#include "devconsole.h"
#include "display.h"
#include "esp_log.h"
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

/* The first screen: how far setting up has got. */
static void show_start(settings_card_t card)
{
    const settings_t *s = settings_get();
    char detail[192];
    if (card == SETTINGS_CARD_MISTAKE) {
        screens_set_status("SET UP", "The settings card needs a fix", settings_mistake());
    } else if (settings_have_wifi()) {
        snprintf(detail, sizeof(detail), "Connecting to \u201c%s\u201d.", s->wifi_name);
        screens_set_status("WI-FI", "Joining the Wi-Fi\u2026", detail);
    } else if (card == SETTINGS_CARD_TEMPLATE) {
        screens_set_status("SET UP", "Fill in the settings card",
                           "The microSD card now has a file called " SETTINGS_FILE ". Fill it in on a computer, "
                           "put the card back and restart the display.");
    } else if (card == SETTINGS_CARD_READ) {
        screens_set_status("SET UP", "No Wi-Fi on the card",
                           "Add the Wi-Fi's name and password to " SETTINGS_FILE " on the microSD card, put it back "
                           "and restart the display.");
    } else {
        screens_set_status("SET UP", "Put in the settings card",
                           "Put a microSD card in the slot on the side and restart the display. It will make a "
                           "settings file on the card to fill in on a computer.");
    }
}

void app_main(void)
{
    nvs_start();
    /* Read which way up it is first, so the first frame is already the right way round. */
    lv_display_rotation_t rotation = orientation_init();
    ESP_ERROR_CHECK(display_start(rotation));
    const settings_card_t card = settings_init();

    lv_lock();
    show_start(card);
    lv_unlock();

    vTaskDelay(pdMS_TO_TICKS(200)); /* let the first frame reach the panel before lighting it */
    display_set_brightness(BRIGHTNESS_DEFAULT);
    ESP_LOGI(TAG, "Showing the first screen at %d degrees (last restart: %s)", rotation * 90,
             devconsole_reset_reason());

    const settings_t *s = settings_get();
    night_start(s->bedtime, BRIGHTNESS_DEFAULT); /* before reading Birdy, which sets its clock */
    orientation_start();
    devconsole_start();

    if (card != SETTINGS_CARD_MISTAKE && settings_have_wifi()) {
        net_start(s->wifi_name, s->wifi_password);
        birdy_start(s->birdy, s->wifi_name);
    }
}
