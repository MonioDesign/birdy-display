/* Made-up data in the shape of Birdy's API, so the screens can be judged on the glass before they
 * read the real thing. The photos are embedded from firmware/main/sample (credits there). */
#pragma once

#include "model.h"

const birdy_latest_t *sample_latest(void);
const birdy_latest_t *sample_last_heard(void); /* what's kept when Birdy can't be reached */
const birdy_today_t *sample_today(void);
const birdy_top_t *sample_top(void);           /* BIRDY_TOP of them */
const birdy_fact_t *sample_fact_number(void);
const birdy_fact_t *sample_fact_bird(void);
const birdy_night_t *sample_night(void);
