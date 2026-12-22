/* What the screens show, in the shape of Birdy's API (CLAUDE.md, "Birdy API"). Whoever fills these
 * owns the strings and photos; the screens only read them while they are built.
 *
 * Birdy may be older or newer than the one this was written against, so anything can be missing:
 * a NULL string or a negative number means "not known", and the screen leaves that part out. */
#pragma once

#include <stdbool.h>

#include "photo.h"

#define BIRDY_HOURS 24

/* /api/today `latest`: the bird just heard. */
typedef struct {
    const char *common_name;
    const char *time;        /* "10:38" */
    int minutes_ago;         /* -1 unless it was today */
    const char *status;      /* /api/phenology key: "winter_visitor" */
    const char *notable;     /* "First this week", or Birdy's warning that it may be a misidentification */
    const char *file_name;   /* BirdNET's recording, for /api/audio/: NULL if Birdy doesn't say */
    birdy_photo_t photo;
} birdy_latest_t;

/* /api/today `soFar` and `hours`. */
typedef struct {
    const char *now;         /* "10:42": how far "so far" reaches */
    int detections;
    int usual_detections;    /* -1 without earlier days to compare with */
    int species;
    int usual_species;
    int hours[BIRDY_HOURS];  /* detections in each hour; -1 for hours still to come */
} birdy_today_t;

/* /api/today `top[]`. */
typedef struct {
    const char *common_name;
    int today;
    int usual_by_now;        /* -1 if not known */
    birdy_photo_t photo;
} birdy_top_t;

#define BIRDY_TOP 5

/* One of /api/insights `facts`. */
typedef struct {
    const char *headline;    /* "Redwings are heard about 40 times a day" */
    const char *detail;
    const char *common_name; /* for a fact about one bird, else NULL */
    const char *status;
    birdy_photo_t photo;
    int index;               /* this is fact `index` of `count`: "2 of 6" */
    int count;
} birdy_fact_t;

/* The night screen, when touched after dusk. */
typedef struct {
    const char *now;         /* "22:14" */
    const char *wake;        /* "07:40": when the dawn chorus starts, or NULL */
    const birdy_today_t *today;
} birdy_night_t;
