/* Birdy's data as the screens show it, filled in by birdy.c. Read and replaced with the LVGL lock
 * held; whoever fills it keeps it unchanged until the next screens_set_live(). */
#pragma once

#include "model.h"

typedef struct {
    const birdy_latest_t *latest;    /* the last bird heard: NULL before the first */
    const birdy_today_t *today;      /* NULL if Birdy didn't say */
    const birdy_top_t *top;
    int top_n;
    const birdy_fact_t *facts;
    int fact_n;
    const char *unreachable_since;   /* "10:12" once Birdy has stopped answering, else NULL */
} birdy_live_t;
