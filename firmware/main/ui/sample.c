#include "sample.h"

/* The JPEGs in firmware/main/sample, embedded by CMakeLists.txt (EMBED_FILES). */
#define EMBEDDED(name)                                                      \
    extern const uint8_t name##_start[] asm("_binary_" #name "_jpg_start"); \
    extern const uint8_t name##_end[] asm("_binary_" #name "_jpg_end");
EMBEDDED(redwing)
EMBEDDED(robin)
EMBEDDED(blue_tit)
EMBEDDED(wren)
EMBEDDED(blackbird)
EMBEDDED(great_tit)
#define PHOTO(name) ((birdy_photo_t){.jpeg = name##_start, .size = (size_t)(name##_end - name##_start)})

const birdy_latest_t *sample_latest(void)
{
    static birdy_latest_t s;
    s = (birdy_latest_t){
        .common_name = "Redwing",
        .time = "10:38",
        .minutes_ago = 4,
        .status = "winter_visitor",
        .notable = "First this week",
        .file_name = "Redwing-91-2026-12-21-birdnet-10:38:12.mp3",
        .photo = PHOTO(redwing),
    };
    return &s;
}

const birdy_latest_t *sample_last_heard(void)
{
    static birdy_latest_t s;
    s = (birdy_latest_t){
        .common_name = "European Robin",
        .time = "10:08",
        .minutes_ago = 34,
        .status = "resident",
        .photo = PHOTO(robin),
    };
    return &s;
}

const birdy_today_t *sample_today(void)
{
    static const birdy_today_t s = {
        .now = "10:42",
        .detections = 212,
        .usual_detections = 180,
        .species = 14,
        .usual_species = 12,
        .hours = {0, 0, 0, 0, 0, 2, 9, 31, 58, 64, 48, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1, -1},
    };
    return &s;
}

const birdy_top_t *sample_top(void)
{
    static birdy_top_t s[BIRDY_TOP];
    s[0] = (birdy_top_t){.common_name = "European Robin", .today = 46, .usual_by_now = 38, .photo = PHOTO(robin)};
    s[1] = (birdy_top_t){.common_name = "Eurasian Blue Tit", .today = 31, .usual_by_now = 29, .photo = PHOTO(blue_tit)};
    s[2] = (birdy_top_t){.common_name = "Eurasian Wren", .today = 27, .usual_by_now = 30, .photo = PHOTO(wren)};
    s[3] = (birdy_top_t){.common_name = "Common Blackbird", .today = 22, .usual_by_now = 15, .photo = PHOTO(blackbird)};
    s[4] = (birdy_top_t){.common_name = "Great Tit", .today = 18, .usual_by_now = 21, .photo = PHOTO(great_tit)};
    return s;
}

const birdy_fact_t *sample_fact_number(void)
{
    static const birdy_fact_t s = {
        .headline = "1,482 calls in a single day",
        .detail = "The record, on 14 May 2026: one every 58 seconds, around the clock.",
        .index = 2,
        .count = 6,
    };
    return &s;
}

const birdy_fact_t *sample_fact_bird(void)
{
    static birdy_fact_t s;
    s = (birdy_fact_t){
        .headline = "Redwings are back for the winter",
        .detail = "Settled in since 18 October, along with Fieldfares.",
        .common_name = "Redwing",
        .status = "winter_visitor",
        .photo = PHOTO(redwing),
        .index = 3,
        .count = 6,
    };
    return &s;
}

const birdy_night_t *sample_night(void)
{
    static const birdy_today_t today = {.detections = 418, .usual_detections = 390, .species = 19, .usual_species = 17};
    static const birdy_night_t s = {.now = "22:14", .wake = "07:40", .today = &today};
    return &s;
}
