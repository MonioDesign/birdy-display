#include "settings.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/esp32_s3_touch_amoled_2_16.h"
#include "cJSON.h"
#include "esp_log.h"
#include "esp_vfs_fat.h"
#include "nvs.h"

static const char *TAG = "settings";
static const char *NS = "settings";
static settings_t s;
static char s_mistake[200];

#define CARD_PATH BSP_SD_MOUNT_POINT "/" SETTINGS_FILE
#define MAX_FILE 4096

/* What a card without settings gets, to fill in on a computer and put back. Birdy's own default
 * address is filled in, as an example of the form and in case it's right. */
static const char TEMPLATE[] = "{\n"
                               "  \"wifi\": {\n"
                               "    \"name\": \"\",\n"
                               "    \"password\": \"\"\n"
                               "  },\n"
                               "  \"birdy\": \"http://birdnetpi.local:3001\",\n"
                               "  \"bedtime\": \"22:30\"\n"
                               "}\n";

static void load_str(nvs_handle_t h, const char *key, char *out, size_t len)
{
    size_t n = len;
    if (nvs_get_str(h, key, out, &n) != ESP_OK) {
        out[0] = '\0';
    }
}

static void load(void)
{
    memset(&s, 0, sizeof(s));
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READONLY, &h) != ESP_OK) {
        return; /* nothing saved yet */
    }
    load_str(h, "wifi_name", s.wifi_name, sizeof(s.wifi_name));
    load_str(h, "wifi_pass", s.wifi_password, sizeof(s.wifi_password));
    load_str(h, "birdy", s.birdy, sizeof(s.birdy));
    load_str(h, "message", s.message, sizeof(s.message));
    load_str(h, "bedtime", s.bedtime, sizeof(s.bedtime));
    uint8_t demo = 0;
    nvs_get_u8(h, "demo", &demo);
    s.demo = demo;
    nvs_close(h);
}

static void save(void)
{
    nvs_handle_t h;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        ESP_LOGE(TAG, "Can't open NVS to save the settings");
        return;
    }
    nvs_set_str(h, "wifi_name", s.wifi_name);
    nvs_set_str(h, "wifi_pass", s.wifi_password);
    nvs_set_str(h, "birdy", s.birdy);
    nvs_set_str(h, "message", s.message);
    nvs_set_str(h, "bedtime", s.bedtime);
    nvs_set_u8(h, "demo", s.demo);
    nvs_commit(h);
    nvs_close(h);
}

static void mistake(const char *fmt, const char *what)
{
    snprintf(s_mistake, sizeof(s_mistake), fmt, what);
    ESP_LOGW(TAG, "%s", s_mistake);
}

/* One setting: a string, into `out` (left empty if it's blank or missing). False (with the mistake
 * noted) if it's there but isn't a string, or is too long. Never logs the value. */
static bool take(const cJSON *parent, const char *key, const char *label, char *out, size_t len)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(parent, key);
    if (!v || cJSON_IsNull(v)) {
        return true;
    }
    if (!cJSON_IsString(v)) {
        /* "password": 0123 would lose its leading zero as a number */
        mistake("%s needs quotes around it, like \"this\".", label);
        return false;
    }
    if (strlen(v->valuestring) >= len) {
        snprintf(s_mistake, sizeof(s_mistake), "%s is too long: it can be at most %u characters.", label,
                 (unsigned)(len - 1));
        ESP_LOGW(TAG, "%s", s_mistake);
        return false;
    }
    strcpy(out, v->valuestring);
    return true;
}

/* A true or false, into `out` (left as it is if it's missing). In quotes is fine too. */
static bool take_bool(const cJSON *parent, const char *key, bool *out)
{
    const cJSON *v = cJSON_GetObjectItemCaseSensitive(parent, key);
    if (!v || cJSON_IsNull(v)) {
        return true;
    }
    const char *text = cJSON_IsString(v) ? v->valuestring : "";
    if (cJSON_IsTrue(v) || !strcmp(text, "true")) {
        *out = true;
    } else if (cJSON_IsFalse(v) || !strcmp(text, "false")) {
        *out = false;
    } else {
        mistake("\"%s\" should be true or false.", key);
        return false;
    }
    return true;
}

/* Birdy's address as the client wants it: with http://, without a trailing slash. */
static void tidy_address(char *a, size_t len)
{
    size_t n = strlen(a);
    while (n > 0 && a[n - 1] == '/') {
        a[--n] = '\0';
    }
    if (n > 0 && !strstr(a, "://")) { /* "birdnetpi.local:3001" is fine too */
        char with[128];
        snprintf(with, sizeof(with), "http://%.*s", (int)(sizeof(with) - 8), a);
        snprintf(a, len, "%s", with);
    }
}

/* A 24-hour time, written back as "07:30" ("7:30" is fine too). False if it isn't one. */
static bool tidy_time(char *t, size_t len)
{
    int h, m;
    char extra;
    if (!t[0]) {
        return true;
    }
    if (sscanf(t, "%d:%d%c", &h, &m, &extra) != 2 || h < 0 || h > 23 || m < 0 || m > 59) {
        return false;
    }
    snprintf(t, len, "%02d:%02d", h, m);
    return true;
}

static int line_of(const char *text, const char *at)
{
    int line = 1;
    for (const char *p = text; p < at && *p; p++) {
        line += *p == '\n';
    }
    return line;
}

/* Read the file into the settings. False, with the mistake noted, if it isn't right. */
static bool parse(char *text)
{
    if (!strncmp(text, "\xEF\xBB\xBF", 3)) {
        memmove(text, text + 3, strlen(text + 3) + 1); /* a byte order mark, as some editors write */
    }
    const char *end = NULL;
    cJSON *root = cJSON_ParseWithOpts(text, &end, false);
    /* When it doesn't read, say why if it's one of TextEdit's: curly quotes typed for " (inside a
     * value, as in the message, they're fine), or rich text */
    if (!cJSON_IsObject(root) && (strstr(text, "\xE2\x80\x9C") || strstr(text, "\xE2\x80\x9D"))) {
        mistake("%s has curly quotes (\xE2\x80\x9C \xE2\x80\x9D). Retype them as straight ones (\"), with "
                "TextEdit's Edit > Substitutions > Smart Quotes off.",
                SETTINGS_FILE);
        cJSON_Delete(root);
        return false;
    }
    if (!cJSON_IsObject(root) && strstr(text, "{\\rtf")) {
        mistake("%s was saved as rich text. In TextEdit, choose Format > Make Plain Text and save it again.",
                SETTINGS_FILE);
        cJSON_Delete(root);
        return false;
    }
    if (!cJSON_IsObject(root)) {
        char where[80];
        snprintf(where, sizeof(where), "%s has a mistake near line %d", SETTINGS_FILE,
                 end ? line_of(text, end) : 1);
        mistake("%s: perhaps a missing comma, quote or bracket.", where);
        cJSON_Delete(root);
        return false;
    }

    /* The card is read as it is: blank or missing means blank, not "keep the last one". Taking the
     * card out is how to keep the settings (and the password) off it. */
    settings_t next = {0};
    const cJSON *wifi = cJSON_GetObjectItemCaseSensitive(root, "wifi");
    bool ok = true;
    if (wifi && !cJSON_IsObject(wifi)) {
        mistake("%s", "\"wifi\" should hold the name and password in { }, as in the example.");
        ok = false;
    }
    ok = ok && take(wifi, "name", "The Wi-Fi's name", next.wifi_name, sizeof(next.wifi_name));
    ok = ok && take(wifi, "password", "The Wi-Fi's password", next.wifi_password, sizeof(next.wifi_password));
    ok = ok && take(root, "birdy", "Birdy's address", next.birdy, sizeof(next.birdy));
    ok = ok && take(root, "message", "The message", next.message, sizeof(next.message));
    ok = ok && take_bool(root, "demo", &next.demo);
    char bedtime[16] = "";
    ok = ok && take(root, "bedtime", "The bedtime", bedtime, sizeof(bedtime));
    if (ok && !tidy_time(bedtime, sizeof(bedtime))) {
        mistake("%s", "The bedtime should be a 24-hour time in quotes, like \"22:30\".");
        ok = false;
    }
    if (ok && bedtime[0]) {
        memcpy(next.bedtime, bedtime, sizeof(next.bedtime) - 1); /* "07:30", tidied to five */
        next.bedtime[sizeof(next.bedtime) - 1] = '\0';
    }
    if (ok) {
        tidy_address(next.birdy, sizeof(next.birdy));
        const cJSON *item;
        cJSON_ArrayForEach(item, root)
        {
            if (strcmp(item->string, "wifi") && strcmp(item->string, "birdy") && strcmp(item->string, "message") &&
                strcmp(item->string, "bedtime") && strcmp(item->string, "demo")) {
                ESP_LOGW(TAG, "Ignoring an unknown setting: %s", item->string);
            }
        }
        s = next;
    }
    memset(&next, 0, sizeof(next));
    cJSON_Delete(root);
    return ok;
}

static uint32_t s_seen; /* what the card held when last read (fingerprint()); 0 before any card */

/* The settings file as a number, to tell when the card has changed: a hash, never 0 or 1. */
static uint32_t fingerprint(const char *text, size_t n)
{
    uint32_t h = 2166136261u; /* FNV-1a */
    for (size_t i = 0; i < n; i++) {
        h = (h ^ (uint8_t)text[i]) * 16777619u;
    }
    return h < 2 ? h + 2 : h;
}

static settings_card_t read_card(void)
{
    if (bsp_sdcard_mount() != ESP_OK) {
        ESP_LOGI(TAG, "No card");
        return SETTINGS_CARD_NONE;
    }
    settings_card_t result = SETTINGS_CARD_NONE;
    FILE *f = fopen(CARD_PATH, "r");
    if (f) {
        char *text = calloc(1, MAX_FILE + 2);
        const size_t n = text ? fread(text, 1, MAX_FILE + 1, f) : 0;
        fclose(f);
        s_seen = fingerprint(text ? text : "", n); /* before parse(), which may change it */
        if (!text) {
            ESP_LOGE(TAG, "No memory to read the card");
        } else if (n > MAX_FILE) {
            mistake("%s is too big to be the settings file.", SETTINGS_FILE);
            result = SETTINGS_CARD_MISTAKE;
        } else if (parse(text)) {
            save();
            result = SETTINGS_CARD_READ;
            ESP_LOGI(TAG, "Read %s from the card", SETTINGS_FILE);
        } else {
            result = SETTINGS_CARD_MISTAKE;
        }
        if (text) {
            memset(text, 0, MAX_FILE + 2); /* it held the password */
            free(text);
        }
    } else if ((f = fopen(CARD_PATH, "w"))) {
        fputs(TEMPLATE, f);
        fclose(f);
        s_seen = fingerprint(TEMPLATE, strlen(TEMPLATE));
        result = SETTINGS_CARD_TEMPLATE;
        ESP_LOGI(TAG, "The card had no %s: wrote one to fill in", SETTINGS_FILE);
    } else {
        ESP_LOGW(TAG, "Can't read or write %s on the card", SETTINGS_FILE);
        s_seen = 1;
    }
    esp_vfs_fat_sdcard_unmount(BSP_SD_MOUNT_POINT, bsp_sdcard); /* the board package doesn't declare its own */
    bsp_sdcard = NULL;
    return result;
}

int settings_get_level(const char *key, int fallback)
{
    nvs_handle_t h;
    int32_t v = fallback;
    if (nvs_open(NS, NVS_READONLY, &h) == ESP_OK) {
        nvs_get_i32(h, key, &v);
        nvs_close(h);
    }
    return (int)v;
}

void settings_set_level(const char *key, int value)
{
    nvs_handle_t h;
    int32_t was = 0;
    if (nvs_open(NS, NVS_READWRITE, &h) != ESP_OK) {
        return;
    }
    if (nvs_get_i32(h, key, &was) != ESP_OK || was != value) {
        nvs_set_i32(h, key, value);
        nvs_commit(h);
    }
    nvs_close(h);
}

const char *settings_set_wifi(const char *name, const char *password)
{
    const size_t n = strlen(name), p = strlen(password);
    if (n == 0 || n >= sizeof(s.wifi_name)) {
        return "the Wi-Fi's name is 1 to 32 characters";
    }
    if (p != 0 && (p < 8 || p >= sizeof(s.wifi_password))) {
        return "a Wi-Fi password is 8 to 64 characters, or none for an open network";
    }
    snprintf(s.wifi_name, sizeof(s.wifi_name), "%s", name);
    snprintf(s.wifi_password, sizeof(s.wifi_password), "%s", password);
    s.demo = false; /* a Wi-Fi given on purpose is to be joined */
    save();
    return NULL;
}

settings_card_t settings_init(void)
{
    load();
    settings_card_t card = read_card();
    /* Never the password itself, only whether there is one */
    ESP_LOGI(TAG, "Wi-Fi \"%s\" (%s), Birdy %s, bedtime %s, demo %s", s.wifi_name,
             s.wifi_password[0] ? "with a password" : "open", s.birdy[0] ? s.birdy : "(not set)",
             s.bedtime[0] ? s.bedtime : "(the default)", s.demo ? "on" : "off");
    return card;
}

bool settings_card_changed(void)
{
    static bool quiet;
    if (!quiet) { /* no card is the usual answer here, not an error to log every few seconds */
        esp_log_level_set("sdmmc_common", ESP_LOG_NONE);
        esp_log_level_set("vfs_fat_sdmmc", ESP_LOG_NONE);
        /* The board package's "long filenames are disabled" checks a setting that doesn't exist:
         * CONFIG_FATFS_LFN_HEAP is on, and birdy-display.json reads fine */
        esp_log_level_set("ESP32-S3-Touch-AMOLED-2.16", ESP_LOG_ERROR);
        quiet = true;
    }
    if (bsp_sdcard_mount() != ESP_OK) {
        return false; /* out of the slot: on its way to a computer, perhaps */
    }
    uint32_t now = 1; /* a card without the file */
    bool read = true;
    FILE *f = fopen(CARD_PATH, "r");
    if (f) {
        char *text = calloc(1, MAX_FILE + 2);
        read = text != NULL;
        if (text) {
            now = fingerprint(text, fread(text, 1, MAX_FILE + 1, f));
            memset(text, 0, MAX_FILE + 2); /* it may hold the password */
            free(text);
        }
        fclose(f);
    }
    esp_vfs_fat_sdcard_unmount(BSP_SD_MOUNT_POINT, bsp_sdcard);
    bsp_sdcard = NULL;
    return read && now != s_seen;
}

const settings_t *settings_get(void)
{
    return &s;
}

bool settings_have_wifi(void)
{
    return s.wifi_name[0] != '\0';
}

const char *settings_mistake(void)
{
    return s_mistake[0] ? s_mistake : NULL;
}
