#include "birdy.h"

#include <ctype.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <time.h>

#include "cJSON.h"
#include "esp_crt_bundle.h"
#include "esp_heap_caps.h"
#include "esp_http_client.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "lwip/inet.h"
#include "lwip/netdb.h"
#include "net.h"
#include "night.h"
#include "nvs.h"
#include "ui/live.h"
#include "ui/screens.h"

static const char *TAG = "birdy";

#define USER_AGENT "BirdyDisplay/0.1 (ESP32-S3)"
#define TODAY_EVERY_MS (30 * 1000)          /* CLAUDE.md: no more often than every 30 s */
#define FACTS_EVERY_MS (15 * 60 * 1000)
#define UNREACHABLE_AFTER 3                 /* missed reads of /api/today, so a minute and a half */
#define PHOTO_WIDTH 500                     /* the Wikipedia thumbnail asked for: the photo is 480 wide */
#define PHOTO_NONE_RETRY_MS (6 * 3600 * 1000) /* Birdy had no photo for the bird */
#define PHOTO_FAIL_RETRY_MS (2 * 60 * 1000) /* the fetch failed */
#define PHOTOS 32                           /* photos kept, 30 to 70 KB each, in PSRAM */
#define MAX_FACTS 16
#define POOL 8192                           /* each snapshot's strings */
#define SUN_RETRY_MS (10 * 60 * 1000)       /* the sunset, when Birdy didn't answer */

static char s_base[128]; /* Birdy's address as on the card: "http://mac-mini.local:3001" */
static char s_wifi[33];

/* ---- Finding Birdy. A name like mac-mini.local is asked for on the network (mDNS), and over Wi-Fi
 * the answer doesn't always come: in testing, a Mac went unanswered for 18 minutes and then answered
 * every time. So the address the name last had is kept, in NVS too, and used when nobody answers.
 * Requests go to that address (s_at); the name stays for what the screen says. ---- */

static char s_host[64];   /* the name in s_base, "mac-mini.local" (or a number: then it's simply that) */
static char s_scheme[12]; /* "http://" */
static char s_rest[48];   /* after the name: ":3001" and any path */
static char s_addr[16];   /* the address the name last had, "192.168.1.20", or "" */
static char s_at[96];     /* the base URL requests go to, with s_addr, or "" before Birdy is found */
static bool s_lost;       /* the name went unanswered, with no address from before */
static bool s_addr_new;   /* s_addr changed: birdy_remember() saves it */

static void split_base(void)
{
    const char *p = strstr(s_base, "://");
    const char *host = p ? p + 3 : s_base;
    snprintf(s_scheme, sizeof(s_scheme), "%.*s", (int)(host - s_base), s_base);
    const size_t n = strcspn(host, ":/");
    snprintf(s_host, sizeof(s_host), "%.*s", (int)n, host);
    snprintf(s_rest, sizeof(s_rest), "%s", host + n);
}

/* Look Birdy's name up (lwIP keeps answers for their lifetime, so mostly this is quick), and set
 * s_at. False if there's nowhere to send a request. */
static bool find_birdy(void)
{
    const struct addrinfo hints = {.ai_family = AF_INET, .ai_socktype = SOCK_STREAM};
    struct addrinfo *res = NULL;
    if (getaddrinfo(s_host, NULL, &hints, &res) == 0 && res) {
        char ip[16];
        inet_ntoa_r(((const struct sockaddr_in *)res->ai_addr)->sin_addr, ip, sizeof(ip));
        if (strcmp(ip, s_addr) != 0) {
            ESP_LOGI(TAG, "Birdy (%s) is at %s", s_host, ip);
            lv_lock(); /* birdy_remember() copies it from main's task */
            snprintf(s_addr, sizeof(s_addr), "%s", ip);
            s_addr_new = true;
            lv_unlock();
        }
        s_lost = false;
    } else if (s_addr[0]) {
        ESP_LOGW(TAG, "No answer for %s: trying its last address, %s", s_host, s_addr);
    } else {
        ESP_LOGW(TAG, "No answer for %s, and no address for it from before", s_host);
        s_lost = true;
    }
    if (res) {
        freeaddrinfo(res);
    }
    if (!s_addr[0]) {
        return false;
    }
    snprintf(s_at, sizeof(s_at), "%s%s%s", s_scheme, s_addr, s_rest);
    return true;
}

#define NVS_NS "birdy"

/* The address from before, if it was for this name. */
static void recall_addr(void)
{
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READONLY, &h) != ESP_OK) {
        return;
    }
    char host[sizeof(s_host)] = "";
    size_t n = sizeof(host);
    if (nvs_get_str(h, "host", host, &n) == ESP_OK && !strcmp(host, s_host)) {
        n = sizeof(s_addr);
        if (nvs_get_str(h, "addr", s_addr, &n) != ESP_OK) {
            s_addr[0] = '\0';
        }
    }
    nvs_close(h);
    if (s_addr[0]) {
        ESP_LOGI(TAG, "Birdy (%s) was last at %s", s_host, s_addr);
    }
}

/* ---- HTTP: a GET into a growing buffer in PSRAM ---- */

typedef struct {
    char *buf;
    size_t len, cap, max;
    time_t date; /* the Date header: when the server answered, UTC */
} body_t;

/* "Mon, 21 Dec 2026 15:12:03 GMT", as HTTP's Date header has it; 0 if it isn't that. */
static time_t http_date(const char *s)
{
    static const char MONTHS[] = "JanFebMarAprMayJunJulAugSepOctNovDec";
    char mon[4] = "";
    struct tm tm = {0};
    if (!s || sscanf(s, "%*3s, %d %3s %d %d:%d:%d", &tm.tm_mday, mon, &tm.tm_year, &tm.tm_hour, &tm.tm_min,
                     &tm.tm_sec) != 6) {
        return 0;
    }
    const char *m = strlen(mon) == 3 ? strstr(MONTHS, mon) : NULL;
    if (!m || (m - MONTHS) % 3) {
        return 0;
    }
    tm.tm_mon = (int)(m - MONTHS) / 3;
    tm.tm_year -= 1900;
    const time_t t = mktime(&tm); /* TZ is UTC (night.c) */
    return t == (time_t)-1 ? 0 : t;
}

static esp_err_t on_http(esp_http_client_event_t *e)
{
    body_t *b = e->user_data;
    if (!b) {
        return ESP_OK;
    }
    if (e->event_id == HTTP_EVENT_ON_HEADER) {
        if (!strcasecmp(e->header_key, "Date")) {
            b->date = http_date(e->header_value);
        }
        return ESP_OK;
    }
    if (e->event_id != HTTP_EVENT_ON_DATA) {
        return ESP_OK;
    }
    const int status = esp_http_client_get_status_code(e->client);
    if (status >= 300 && status < 400) {
        return ESP_OK; /* a redirect's own body: the client follows it */
    }
    if (b->len + e->data_len + 1 > b->cap) {
        size_t cap = b->cap ? b->cap * 2 : 16 * 1024;
        while (cap < b->len + e->data_len + 1) {
            cap *= 2;
        }
        if (cap > b->max) {
            return ESP_FAIL;
        }
        char *grown = heap_caps_realloc(b->buf, cap, MALLOC_CAP_SPIRAM);
        if (!grown) {
            return ESP_FAIL;
        }
        b->buf = grown;
        b->cap = cap;
    }
    memcpy(b->buf + b->len, e->data, e->data_len);
    b->len += e->data_len;
    b->buf[b->len] = '\0';
    return ESP_OK;
}

/* The HTTP status (200 with the body in `b`, to be freed), or -1 if it couldn't connect. */
static int http_get(const char *url, body_t *b, size_t max, int timeout_ms)
{
    *b = (body_t){.max = max};
    const esp_http_client_config_t cfg = {
        .url = url,
        .event_handler = on_http,
        .user_data = b,
        .timeout_ms = timeout_ms,
        .user_agent = USER_AGENT,
        .crt_bundle_attach = esp_crt_bundle_attach,
        .max_redirection_count = 3,
        .buffer_size = 2048,
        /* The request line holds the whole address, and a photo's can be long: the Song Thrush's
         * file name is in Russian, 587 characters percent-encoded, past the default 512. */
        .buffer_size_tx = 2048,
    };
    esp_http_client_handle_t h = esp_http_client_init(&cfg);
    if (!h) {
        return -1;
    }
    const esp_err_t err = esp_http_client_perform(h);
    const int status = err == ESP_OK ? esp_http_client_get_status_code(h) : -1;
    esp_http_client_cleanup(h);
    if (status != 200 || !b->buf) {
        free(b->buf);
        *b = (body_t){0};
        return status == 200 ? -1 : status;
    }
    return status;
}

int birdy_get(const char *url, char **buf, size_t *len, size_t max, int timeout_ms)
{
    body_t b;
    const int status = http_get(url, &b, max, timeout_ms);
    *buf = b.buf;
    *len = b.len;
    return status;
}

bool birdy_recording_url(const char *file, char *out, size_t len)
{
    if (!s_at[0] || !file || !file[0]) {
        return false;
    }
    /* "Great_Tit-86-2026-12-21-birdnet-15:21:05.mp3", percent-encoded but for what's always safe */
    size_t n = (size_t)snprintf(out, len, "%s/api/audio/", s_at);
    for (const unsigned char *c = (const unsigned char *)file; *c && n + 4 < len; c++) {
        n += (size_t)(isalnum(*c) || strchr("-_.~", *c) ? snprintf(out + n, len - n, "%c", *c)
                                                        : snprintf(out + n, len - n, "%%%02X", *c));
    }
    return n + 4 < len;
}

/* ---- What Birdy said, kept as the screens' model ---- */

typedef struct {
    char *chars;
    size_t used, cap;
} pool_t;

static const char *keep(pool_t *p, const char *s)
{
    if (!s) {
        return NULL;
    }
    const size_t n = strlen(s) + 1;
    if (p->used + n > p->cap) {
        return NULL;
    }
    char *out = p->chars + p->used;
    memcpy(out, s, n);
    p->used += n;
    return out;
}

typedef struct {
    birdy_latest_t latest;
    bool has_latest;
    const char *latest_sci;
    birdy_today_t today;
    bool has_today;
    birdy_top_t top[BIRDY_TOP];
    const char *top_sci[BIRDY_TOP];
    int top_n;
    char since[8]; /* Birdy's clock when it answered: "can't reach Birdy since" */
    char date[11]; /* Birdy's local date, "2026-12-21" */
    int chorus_min; /* when the dawn chorus usually starts, minutes after midnight, or -1 */
    pool_t pool;
    char chars[POOL];
} today_t;

typedef struct {
    birdy_fact_t facts[MAX_FACTS];
    const char *sci[MAX_FACTS];
    int n;
    pool_t pool;
    char chars[POOL * 2];
} facts_t;

static today_t *s_today;  /* replaced and read with the LVGL lock held */
static facts_t *s_facts;
static bool s_unreachable;
static char s_since[8];
static birdy_live_t s_live;
static int64_t s_last_ok_ms = -1;
static int s_misses;

static void *psram_calloc(size_t size)
{
    return heap_caps_calloc(1, size, MALLOC_CAP_SPIRAM);
}

static const cJSON *item(const cJSON *o, const char *key)
{
    return cJSON_GetObjectItemCaseSensitive(o, key);
}

static const char *str(const cJSON *o, const char *key)
{
    const cJSON *v = item(o, key);
    return cJSON_IsString(v) ? v->valuestring : NULL;
}

/* A count, rounded (Birdy's usual is a median, so it may be 449.5), or -1 if there isn't one. */
static int num(const cJSON *o, const char *key)
{
    const cJSON *v = item(o, key);
    return cJSON_IsNumber(v) ? (int)lround(v->valuedouble) : -1;
}

static today_t *parse_today(const char *json, const today_t *prev)
{
    cJSON *root = cJSON_Parse(json);
    if (!cJSON_IsObject(root)) {
        cJSON_Delete(root);
        return NULL;
    }
    today_t *t = psram_calloc(sizeof(today_t));
    if (!t) {
        cJSON_Delete(root);
        return NULL;
    }
    t->pool = (pool_t){.chars = t->chars, .cap = sizeof(t->chars)};
    pool_t *p = &t->pool;

    const cJSON *latest = item(root, "latest");
    if (cJSON_IsObject(latest) && str(latest, "commonName")) {
        t->latest = (birdy_latest_t){
            .common_name = keep(p, str(latest, "commonName")),
            .time = keep(p, str(latest, "time")),
            .minutes_ago = num(latest, "minutesAgo"),
            .status = keep(p, str(latest, "status")),
            .notable = keep(p, str(latest, "notable")),
            .file_name = keep(p, str(latest, "fileName")),
        };
        t->latest_sci = keep(p, str(latest, "scientificName"));
        t->has_latest = true;
    } else if (prev && prev->has_latest) {
        /* Nothing heard yet today: keep showing the last bird, without "minutes ago" */
        t->latest = (birdy_latest_t){
            .common_name = keep(p, prev->latest.common_name),
            .time = keep(p, prev->latest.time),
            .minutes_ago = -1,
            .status = keep(p, prev->latest.status),
            .file_name = keep(p, prev->latest.file_name),
        };
        t->latest_sci = keep(p, prev->latest_sci);
        t->has_latest = true;
    }

    const cJSON *so = item(root, "soFar");
    if (cJSON_IsObject(so) && num(so, "detections") >= 0) {
        t->has_today = true;
        t->today.detections = num(so, "detections");
        t->today.usual_detections = num(so, "usualDetections");
        t->today.species = num(so, "species");
        t->today.usual_species = num(so, "usualSpecies");
        t->today.now = keep(p, str(so, "cutoff"));
    }
    for (int h = 0; h < BIRDY_HOURS; h++) {
        t->today.hours[h] = -1;
    }
    const cJSON *hour;
    cJSON_ArrayForEach(hour, item(root, "hours"))
    {
        const int h = num(hour, "hour");
        if (h >= 0 && h < BIRDY_HOURS) {
            t->today.hours[h] = num(hour, "today"); /* null, so -1, for hours still to come */
        }
    }

    const cJSON *top;
    cJSON_ArrayForEach(top, item(root, "top"))
    {
        if (t->top_n == BIRDY_TOP || !str(top, "commonName")) {
            continue;
        }
        t->top[t->top_n] = (birdy_top_t){
            .common_name = keep(p, str(top, "commonName")),
            .today = num(top, "today"),
            .usual_by_now = num(top, "usualByNow"),
        };
        t->top_sci[t->top_n++] = keep(p, str(top, "scientificName"));
    }

    const char *since = t->today.now ? t->today.now : t->latest.time;
    snprintf(t->since, sizeof(t->since), "%s", since ? since : "");
    const char *date = str(root, "date");
    snprintf(t->date, sizeof(t->date), "%s", date ? date : "");

    /* The dawn chorus: usually this long before sunrise (the last week's median), with today's
     * sunrise; or failing that, when it started today. For waking the screen tomorrow. */
    const cJSON *chorus = item(root, "chorus");
    const cJSON *sunrise = item(chorus, "sunrise"), *usual = item(chorus, "usualRelToSunrise");
    const cJSON *onset = item(chorus, "onset");
    t->chorus_min = -1;
    if (cJSON_IsNumber(sunrise) && cJSON_IsNumber(usual)) {
        t->chorus_min = (int)lround(sunrise->valuedouble + usual->valuedouble);
    } else if (cJSON_IsNumber(onset)) {
        t->chorus_min = (int)lround(onset->valuedouble);
    }
    if (t->chorus_min < 0 || t->chorus_min >= 24 * 60) {
        t->chorus_min = -1;
    }
    cJSON_Delete(root);
    return t;
}

static void add_facts(facts_t *f, const cJSON *list)
{
    const cJSON *fact;
    cJSON_ArrayForEach(fact, list)
    {
        if (f->n == MAX_FACTS || !str(fact, "headline")) {
            continue;
        }
        const cJSON *species = item(fact, "species");
        f->facts[f->n] = (birdy_fact_t){
            .headline = keep(&f->pool, str(fact, "headline")),
            .detail = keep(&f->pool, str(fact, "detail")),
            .common_name = cJSON_IsObject(species) ? keep(&f->pool, str(species, "commonName")) : NULL,
        };
        f->sci[f->n] = cJSON_IsObject(species) ? keep(&f->pool, str(species, "scientificName")) : NULL;
        if (f->facts[f->n].headline) {
            f->n++;
        }
    }
}

/* /api/insights `facts`: { shown, more } now, perhaps a plain list in another version. */
static facts_t *parse_facts(const char *json)
{
    cJSON *root = cJSON_Parse(json);
    const cJSON *facts = item(root, "facts");
    if (!facts) {
        cJSON_Delete(root);
        return NULL;
    }
    facts_t *f = psram_calloc(sizeof(facts_t));
    if (!f) {
        cJSON_Delete(root);
        return NULL;
    }
    f->pool = (pool_t){.chars = f->chars, .cap = sizeof(f->chars)};
    if (cJSON_IsArray(facts)) {
        add_facts(f, facts);
    } else {
        add_facts(f, item(facts, "shown"));
        add_facts(f, item(facts, "more"));
    }
    for (int i = 0; i < f->n; i++) {
        f->facts[i].index = i + 1;
        f->facts[i].count = f->n;
    }
    cJSON_Delete(root);
    return f;
}

/* ---- Photos: each bird's JPEG, kept by scientific name ---- */

typedef struct {
    char sci[64];
    uint8_t *jpeg;
    size_t size;
    int64_t retry_at_ms; /* without a photo: when to try again */
    uint32_t used;
} photo_t;

static photo_t s_photos[PHOTOS];
static uint32_t s_tick;

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static photo_t *photo_find(const char *sci)
{
    for (int i = 0; sci && i < PHOTOS; i++) {
        if (s_photos[i].sci[0] && !strcmp(s_photos[i].sci, sci)) {
            return &s_photos[i];
        }
    }
    return NULL;
}

static birdy_photo_t photo_of(const char *sci)
{
    photo_t *p = photo_find(sci);
    if (!p || !p->jpeg) {
        return (birdy_photo_t){0};
    }
    p->used = ++s_tick;
    return (birdy_photo_t){.jpeg = p->jpeg, .size = p->size};
}

/* Whether the screens may still need this bird's photo. */
static bool photo_wanted(const char *sci)
{
    if (s_today) {
        if (s_today->latest_sci && !strcmp(s_today->latest_sci, sci)) {
            return true;
        }
        for (int i = 0; i < s_today->top_n; i++) {
            if (s_today->top_sci[i] && !strcmp(s_today->top_sci[i], sci)) {
                return true;
            }
        }
    }
    for (int i = 0; s_facts && i < s_facts->n; i++) {
        if (s_facts->sci[i] && !strcmp(s_facts->sci[i], sci)) {
            return true;
        }
    }
    return false;
}

/* A place for a bird's photo: its own, an empty one, or the least recently used that isn't wanted. */
static photo_t *photo_slot(const char *sci)
{
    photo_t *p = photo_find(sci);
    for (int i = 0; !p && i < PHOTOS; i++) {
        if (!s_photos[i].sci[0]) {
            p = &s_photos[i];
        }
    }
    for (int i = 0; !p && i < PHOTOS; i++) {
        if (!photo_wanted(s_photos[i].sci) && (!p || s_photos[i].used < p->used)) {
            p = &s_photos[i];
        }
    }
    return p;
}

/* Ask Wikipedia for a thumbnail at least PHOTO_WIDTH wide: ".../330px-Robin.jpg" becomes 500px. */
static void widen(char *url, size_t cap)
{
    char *px = strstr(url, "px-");
    if (!px) {
        return;
    }
    char *digits = px;
    while (digits > url && isdigit((unsigned char)digits[-1])) {
        digits--;
    }
    if (digits == px || digits == url || digits[-1] != '/' || atoi(digits) >= PHOTO_WIDTH) {
        return;
    }
    char width[12];
    const size_t w = (size_t)snprintf(width, sizeof(width), "%d", PHOTO_WIDTH);
    const size_t tail = strlen(px) + 1; /* "px-" to the end, with its '\0': can be long (fetch_photo) */
    if ((size_t)(digits - url) + w + tail > cap) {
        return;
    }
    memmove(digits + w, px, tail);
    memcpy(digits, width, w);
}

/* Fetch one bird's photo. Returns when to try again if there's none (0 on success). */
static int64_t fetch_photo(const char *sci, body_t *jpeg)
{
    char url[256];
    int n = snprintf(url, sizeof(url), "%s/api/images/", s_at);
    for (const char *c = sci; *c && n < (int)sizeof(url) - 4; c++) {
        n += *c == ' ' ? snprintf(url + n, sizeof(url) - n, "%%20") : snprintf(url + n, sizeof(url) - n, "%c", *c);
    }
    body_t b;
    if (http_get(url, &b, 64 * 1024, 10000) != 200) {
        return PHOTO_FAIL_RETRY_MS;
    }
    cJSON *root = cJSON_Parse(b.buf);
    free(b.buf);
    const char *image = str(root, "imageUrl");
    if (!image || strncmp(image, "http", 4) != 0) {
        cJSON_Delete(root);
        ESP_LOGI(TAG, "No photo for %s", sci);
        return PHOTO_NONE_RETRY_MS;
    }
    /* Sized to the address: a file name in another script is long once percent-encoded (the Song
     * Thrush's is 587 characters), and cutting it short makes a bad request. */
    const size_t cap = strlen(image) + 8; /* widen() may add a digit */
    char *img = heap_caps_malloc(cap, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!img) {
        cJSON_Delete(root);
        return PHOTO_FAIL_RETRY_MS;
    }
    snprintf(img, cap, "%s", image);
    cJSON_Delete(root);
    widen(img, cap);
    const int status = http_get(img, jpeg, 512 * 1024, 15000);
    heap_caps_free(img);
    if (status != 200) {
        ESP_LOGW(TAG, "Photo for %s: HTTP %d", sci, status);
        return PHOTO_FAIL_RETRY_MS;
    }
    if (jpeg->len < 4 || (uint8_t)jpeg->buf[0] != 0xFF || (uint8_t)jpeg->buf[1] != 0xD8) {
        ESP_LOGI(TAG, "The photo for %s isn't a JPEG", sci); /* a PNG or SVG thumbnail */
        free(jpeg->buf);
        return PHOTO_NONE_RETRY_MS;
    }
    return 0;
}

/* ---- Handing it to the screens (with the LVGL lock held) ---- */

static void publish(void)
{
    if (s_today) {
        s_today->latest.photo = photo_of(s_today->latest_sci);
        for (int i = 0; i < s_today->top_n; i++) {
            s_today->top[i].photo = photo_of(s_today->top_sci[i]);
        }
    }
    for (int i = 0; s_facts && i < s_facts->n; i++) {
        s_facts->facts[i].photo = photo_of(s_facts->sci[i]);
    }
    s_live = (birdy_live_t){
        .latest = s_today && s_today->has_latest ? &s_today->latest : NULL,
        .today = s_today && s_today->has_today ? &s_today->today : NULL,
        .top = s_today ? s_today->top : NULL,
        .top_n = s_today ? s_today->top_n : 0,
        .facts = s_facts ? s_facts->facts : NULL,
        .fact_n = s_facts ? s_facts->n : 0,
        .unreachable_since = s_unreachable && s_since[0] ? s_since : NULL,
    };
    screens_set_live(&s_live);
}

/* The next bird whose photo is missing and due a try, or NULL. */
static const char *photo_due(void)
{
    const char *want[1 + BIRDY_TOP + MAX_FACTS];
    int n = 0;
    lv_lock();
    if (s_today) {
        want[n++] = s_today->latest_sci;
        for (int i = 0; i < s_today->top_n; i++) {
            want[n++] = s_today->top_sci[i];
        }
    }
    for (int i = 0; s_facts && i < s_facts->n; i++) {
        want[n++] = s_facts->sci[i];
    }
    const char *due = NULL;
    for (int i = 0; i < n && !due; i++) {
        if (!want[i]) {
            continue;
        }
        const photo_t *p = photo_find(want[i]);
        if (!p || (!p->jpeg && now_ms() >= p->retry_at_ms)) {
            due = want[i];
        }
    }
    lv_unlock();
    return due;
}

static void fetch_photos(void)
{
    char sci[64];
    for (int i = 0; i < 3; i++) { /* a few at a time, between reads of Birdy */
        const char *due = photo_due();
        if (!due) {
            return;
        }
        snprintf(sci, sizeof(sci), "%s", due); /* the snapshot may change while fetching */
        body_t jpeg = {0};
        const int64_t retry = fetch_photo(sci, &jpeg);
        lv_lock();
        photo_t *p = photo_slot(sci);
        if (p) {
            free(p->jpeg); /* no screen holds it: they decode it as they're built */
            *p = (photo_t){.used = ++s_tick};
            snprintf(p->sci, sizeof(p->sci), "%s", sci);
            if (retry == 0) {
                p->jpeg = heap_caps_realloc(jpeg.buf, jpeg.len, MALLOC_CAP_SPIRAM);
                p->size = jpeg.len;
                jpeg.buf = NULL;
                ESP_LOGI(TAG, "Photo for %s: %u bytes", sci, (unsigned)p->size);
            } else {
                p->retry_at_ms = now_ms() + retry;
            }
            if (retry == 0) {
                publish(); /* show it */
            }
        }
        lv_unlock();
        free(jpeg.buf);
    }
}

/* ---- Reading Birdy ---- */

static bool read_today(void)
{
    char url[192];
    snprintf(url, sizeof(url), "%s/api/today", s_at);
    body_t b;
    const int status = http_get(url, &b, 256 * 1024, 10000);
    if (status != 200) {
        ESP_LOGW(TAG, "/api/today: %s %d", status < 0 ? "no answer" : "HTTP", status);
        return false;
    }
    lv_lock();
    today_t *t = parse_today(b.buf, s_today);
    lv_unlock();
    const time_t answered = b.date;
    free(b.buf);
    if (!t) {
        ESP_LOGW(TAG, "/api/today: not the JSON expected");
        return false;
    }
    lv_lock();
    today_t *old = s_today;
    s_today = t;
    s_unreachable = false;
    snprintf(s_since, sizeof(s_since), "%s", t->since);
    publish();
    night_set_clock(answered, t->date, t->today.now);
    night_set_sun(-1, t->chorus_min);
    lv_unlock();
    free(old);
    return true;
}

static bool read_facts(void)
{
    char url[192];
    snprintf(url, sizeof(url), "%s/api/insights", s_at);
    body_t b;
    const int status = http_get(url, &b, 1024 * 1024, 20000);
    if (status != 200) {
        ESP_LOGW(TAG, "/api/insights: %s %d", status < 0 ? "no answer" : "HTTP", status);
        return status == 404; /* an older Birdy without facts: don't keep asking */
    }
    facts_t *f = parse_facts(b.buf);
    free(b.buf);
    if (!f) {
        return true; /* no facts in this version */
    }
    ESP_LOGI(TAG, "%d facts", f->n);
    lv_lock();
    facts_t *old = s_facts;
    s_facts = f;
    publish();
    lv_unlock();
    free(old);
    return true;
}

/* Today's sunset, once a day, for dimming at dusk. /api/series/days for the last few days, as
 * today's may not be in yet; an older Birdy without it just means no dimming. */
static char s_sun_date[11];  /* the day it was read for */
static int64_t s_sun_next_ms;

static void read_sun(void)
{
    char date[11];
    lv_lock();
    snprintf(date, sizeof(date), "%s", s_today ? s_today->date : "");
    lv_unlock();
    struct tm tm = {0};
    if (!date[0] || !strcmp(date, s_sun_date) || now_ms() < s_sun_next_ms ||
        sscanf(date, "%d-%d-%d", &tm.tm_year, &tm.tm_mon, &tm.tm_mday) != 3) {
        return;
    }
    tm.tm_year -= 1900;
    tm.tm_mon -= 1;
    tm.tm_hour = 12;
    const time_t from = mktime(&tm) - 3 * 24 * 3600;
    struct tm f;
    gmtime_r(&from, &f);
    char url[256];
    snprintf(url, sizeof(url), "%s/api/series/days?from=%04d-%02d-%02d&to=%s", s_at, f.tm_year + 1900,
             f.tm_mon + 1, f.tm_mday, date);
    body_t b;
    const int status = http_get(url, &b, 64 * 1024, 10000);
    if (status < 0 || status >= 500) {
        s_sun_next_ms = now_ms() + SUN_RETRY_MS;
        return;
    }
    snprintf(s_sun_date, sizeof(s_sun_date), "%s", date); /* answered: not again today */
    if (status != 200) {
        ESP_LOGI(TAG, "No sunset from Birdy (HTTP %d): no dimming at dusk", status);
        return;
    }
    cJSON *root = cJSON_Parse(b.buf);
    free(b.buf);
    int sunset = -1;
    const cJSON *day;
    cJSON_ArrayForEach(day, item(root, "days"))
    {
        const cJSON *v = item(day, "sunsetMin"); /* in date order: the last is the latest */
        if (cJSON_IsNumber(v) && v->valuedouble >= 0 && v->valuedouble < 24 * 60) {
            sunset = (int)lround(v->valuedouble);
        }
    }
    cJSON_Delete(root);
    lv_lock();
    night_set_sun(sunset, -1);
    lv_unlock();
}

/* Before the first data: what the screen says, from how far it has got. */
static void show_progress(void)
{
    char title[64];
    char detail[256];
    const char *eyebrow = net_state() == NET_CONNECTED ? "BIRDY" : "WI-FI";
    switch (net_state()) {
    case NET_NOT_FOUND:
        snprintf(title, sizeof(title), "Can't find the Wi-Fi");
        snprintf(detail, sizeof(detail),
                 "Nothing called \u201c%s\u201d is in range. The display needs 2.4 GHz Wi-Fi: check the name on the "
                 "settings card.",
                 s_wifi);
        break;
    case NET_REFUSED:
        snprintf(title, sizeof(title), "The Wi-Fi said no");
        snprintf(detail, sizeof(detail),
                 "\u201c%s\u201d wouldn't let the display join. Check the password on the settings card.", s_wifi);
        break;
    case NET_JOINING:
        snprintf(title, sizeof(title), "Joining the Wi-Fi\u2026");
        snprintf(detail, sizeof(detail), "Connecting to \u201c%s\u201d.", s_wifi);
        break;
    default:
        if (!s_base[0]) {
            snprintf(title, sizeof(title), "Where's Birdy?");
            snprintf(detail, sizeof(detail),
                     "Add Birdy's address to the settings card, as \"birdy\": \"http://birdnetpi.local:3001\"");
        } else if (s_lost) {
            snprintf(title, sizeof(title), "Can't find Birdy");
            snprintf(detail, sizeof(detail),
                     "Nothing on the network answers to %s. Is Birdy's computer on? Its IP address (like "
                     "192.168.1.20) works on the settings card too.",
                     s_host);
        } else if (s_misses == 0) {
            snprintf(title, sizeof(title), "Looking for Birdy\u2026");
            snprintf(detail, sizeof(detail), "At %s", s_base);
        } else {
            snprintf(title, sizeof(title), "Birdy isn't answering");
            snprintf(detail, sizeof(detail),
                     "Nothing from %s yet. Is Birdy running, and is the address on the settings card right?", s_base);
        }
    }
    lv_lock();
    screens_set_status(eyebrow, title, detail);
    lv_unlock();
}

static void task(void *arg)
{
    int64_t next_today = 0;
    int64_t next_facts = 0;
    while (true) {
        if (s_last_ok_ms < 0) {
            show_progress();
        }
        if (net_state() != NET_CONNECTED || !s_base[0]) {
            vTaskDelay(pdMS_TO_TICKS(1000));
            continue;
        }
        if (now_ms() >= next_today) {
            next_today = now_ms() + TODAY_EVERY_MS;
            if (find_birdy() && read_today()) {
                s_misses = 0;
                s_last_ok_ms = now_ms();
            } else if (++s_misses >= UNREACHABLE_AFTER && s_today && !s_unreachable) {
                ESP_LOGW(TAG, "Can't reach Birdy: showing the last data, from %s", s_since);
                lv_lock();
                s_unreachable = true;
                publish();
                lv_unlock();
            }
        }
        if (s_last_ok_ms >= 0) {
            read_sun();
        }
        if (s_last_ok_ms >= 0 && now_ms() >= next_facts) {
            next_facts = now_ms() + (read_facts() ? FACTS_EVERY_MS : 60 * 1000);
        }
        if (s_last_ok_ms >= 0) {
            fetch_photos();
        }
        vTaskDelay(pdMS_TO_TICKS(1000));
    }
}

void birdy_start(const char *base_url, const char *wifi_name)
{
    snprintf(s_base, sizeof(s_base), "%s", base_url);
    snprintf(s_wifi, sizeof(s_wifi), "%s", wifi_name);
    split_base();
    recall_addr();
    /* TLS and JSON want a deep stack. Internal RAM is scarce (the display's DMA buffers), so it's
     * in PSRAM: fine for a task that never writes to flash. */
    if (xTaskCreatePinnedToCoreWithCaps(task, "birdy", 12 * 1024, NULL, 3, NULL, 0, MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGE(TAG, "Can't start reading Birdy: no memory for the task");
    }
}

void birdy_remember(void)
{
    char host[sizeof(s_host)], addr[sizeof(s_addr)];
    lv_lock(); /* find_birdy() changes the address under it */
    const bool changed = s_addr_new;
    s_addr_new = false;
    snprintf(host, sizeof(host), "%s", s_host);
    snprintf(addr, sizeof(addr), "%s", s_addr);
    lv_unlock();
    if (!changed) {
        return;
    }
    nvs_handle_t h;
    if (nvs_open(NVS_NS, NVS_READWRITE, &h) == ESP_OK) {
        nvs_set_str(h, "host", host);
        nvs_set_str(h, "addr", addr);
        nvs_commit(h);
        nvs_close(h);
    }
}

void birdy_describe(char *wifi, size_t wifi_len, char *birdy, size_t birdy_len)
{
    static const char *NET[] = {"Joining the Wi-Fi", "Wi-Fi connected", "Wi-Fi not found", "Wi-Fi refused the password"};
    snprintf(wifi, wifi_len, "%s%s%s", NET[net_state()], net_state() == NET_CONNECTED ? ", " : "",
             net_state() == NET_CONNECTED ? net_address() : "");
    const char *base = s_base[0] ? s_base : "(not set)";
    const char *scheme = strstr(base, "://");
    base = scheme ? scheme + 3 : base; /* "birdnetpi.local:3001": shorter, and no break after "http:" */
    if (s_last_ok_ms < 0) {
        snprintf(birdy, birdy_len, "Birdy at %s, not reached yet", base);
    } else {
        const long long s = (now_ms() - s_last_ok_ms) / 1000;
        snprintf(birdy, birdy_len, "Birdy at %s, reached %lld %s ago", base, s < 120 ? s : s / 60,
                 s < 120 ? "s" : "min");
    }
}

void birdy_print_status(void)
{
    static const char *NET[] = {"joining", "connected", "network not found", "refused (password?)"};
    printf("Wi-Fi: %s, %s %s\n", s_wifi, NET[net_state()], net_address());
    printf("Birdy: %s%s%s%s\n", s_base[0] ? s_base : "(not set)", s_addr[0] ? " (at " : "", s_addr,
           s_addr[0] ? (s_lost ? ", not answering to its name)" : ")") : (s_lost ? " (no answer to its name)" : ""));
    if (s_last_ok_ms < 0) {
        printf("Not reached yet (%d misses)\n", s_misses);
    } else {
        printf("Last reached %lld s ago%s; %d misses since\n", (now_ms() - s_last_ok_ms) / 1000,
               s_unreachable ? " (showing as unreachable)" : "", s_misses);
    }
    lv_lock();
    if (s_today) {
        printf("Latest: %s at %s; today %d (usually %d), %d species; top %d\n",
               s_today->latest.common_name ? s_today->latest.common_name : "-",
               s_today->latest.time ? s_today->latest.time : "-", s_today->today.detections,
               s_today->today.usual_detections, s_today->today.species, s_today->top_n);
    }
    printf("Facts: %d\n", s_facts ? s_facts->n : 0);
    int photos = 0;
    size_t bytes = 0;
    for (int i = 0; i < PHOTOS; i++) {
        if (s_photos[i].jpeg) {
            photos++;
            bytes += s_photos[i].size;
        }
    }
    lv_unlock();
    printf("Photos: %d (%u KB)\n", photos, (unsigned)(bytes / 1024));
    printf("Free: %u KB internal (largest block %u KB), %u KB PSRAM\n",
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL) / 1024),
           (unsigned)(heap_caps_get_free_size(MALLOC_CAP_SPIRAM) / 1024));
}
