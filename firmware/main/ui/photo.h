/* Birds' photos: JPEG bytes (Wikipedia's thumbnails, through Birdy's /api/images) decoded once and
 * cut to fill a frame. Call with the LVGL lock held. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "lvgl.h"

/* A photo as JPEG bytes. Empty (NULL, 0) when there is none. */
typedef struct {
    const uint8_t *jpeg;
    size_t size;
} birdy_photo_t;

/* The photo filling `w` x `h` (as CSS object-fit: cover, centred), with its corners rounded by
 * `radius` (LV_RADIUS_CIRCLE for a round one). Without a photo, or with one that won't decode, an
 * empty shape in sunken, so the layout stays the same. The decoded pixels are freed with it. */
lv_obj_t *photo_create(lv_obj_t *parent, const birdy_photo_t *photo, int32_t w, int32_t h, int32_t radius);
