#include "photo.h"

#include <math.h>
#include <stdlib.h>

#include "esp_jpeg_dec.h"
#include "esp_log.h"
#include "theme.h"

static const char *TAG = "photo";

static int up8(float v)
{
    return ((int)ceilf(v) + 7) & ~7;
}

static void free_image(lv_event_t *e)
{
    lv_image_dsc_t *img = lv_event_get_user_data(e);
    lv_image_cache_drop(img);
    jpeg_free_align((void *)img->data);
    free(img);
}

/* Decode at the smallest size that still covers w x h. The decoder only scales down, by up to 1/8,
 * to sizes that are multiples of 8, so the result can be a little bigger than asked: the image
 * widget cuts it to the frame. */
static lv_image_dsc_t *decode(const birdy_photo_t *photo, int32_t w, int32_t h)
{
    jpeg_dec_config_t cfg = DEFAULT_JPEG_DEC_CONFIG();
    cfg.output_type = JPEG_PIXEL_FORMAT_RGB565_LE;
    jpeg_dec_io_t io = {.inbuf = (uint8_t *)photo->jpeg, .inbuf_len = (int)photo->size};
    jpeg_dec_header_info_t info;
    jpeg_dec_handle_t dec = NULL;

    if (jpeg_dec_open(&cfg, &dec) != JPEG_ERR_OK) {
        return NULL;
    }
    jpeg_error_t err = jpeg_dec_parse_header(dec, &io, &info);
    jpeg_dec_close(dec);
    if (err != JPEG_ERR_OK || info.width == 0 || info.height == 0) {
        ESP_LOGW(TAG, "Not a JPEG we can read (%d)", err);
        return NULL;
    }

    const float ratio = fmaxf((float)w / info.width, (float)h / info.height);
    if (ratio < 1.0f) {
        const float r = fmaxf(ratio, 0.125f);
        const int sw = up8(info.width * r), sh = up8(info.height * r);
        if (sw <= info.width && sh <= info.height && (sw < info.width || sh < info.height)) {
            cfg.scale.width = sw;
            cfg.scale.height = sh;
        }
    }

    lv_image_dsc_t *img = NULL;
    uint8_t *out = NULL;
    int out_len = 0;
    io = (jpeg_dec_io_t){.inbuf = (uint8_t *)photo->jpeg, .inbuf_len = (int)photo->size};
    if (jpeg_dec_open(&cfg, &dec) != JPEG_ERR_OK) {
        return NULL;
    }
    if (jpeg_dec_parse_header(dec, &io, &info) != JPEG_ERR_OK || jpeg_dec_get_outbuf_len(dec, &out_len) != JPEG_ERR_OK) {
        goto fail;
    }
    out = jpeg_calloc_align(out_len, 16);
    img = calloc(1, sizeof(*img));
    if (!out || !img) {
        ESP_LOGW(TAG, "No memory for a %d byte photo", out_len);
        goto fail;
    }
    io.outbuf = out;
    if (jpeg_dec_process(dec, &io) != JPEG_ERR_OK) {
        ESP_LOGW(TAG, "The photo didn't decode");
        goto fail;
    }
    jpeg_dec_close(dec);

    const int out_w = cfg.scale.width ? cfg.scale.width : info.width;
    const int out_h = cfg.scale.height ? cfg.scale.height : info.height;
    img->header.magic = LV_IMAGE_HEADER_MAGIC;
    img->header.cf = LV_COLOR_FORMAT_RGB565;
    img->header.w = out_w;
    img->header.h = out_h;
    img->header.stride = out_w * 2;
    img->data = out;
    img->data_size = out_w * out_h * 2;
    return img;

fail:
    jpeg_dec_close(dec);
    jpeg_free_align(out);
    free(img);
    return NULL;
}

lv_obj_t *photo_create(lv_obj_t *parent, const birdy_photo_t *photo, int32_t w, int32_t h, int32_t radius)
{
    /* The frame: it clips the photo to its shape, and stands in for it when there is none. */
    lv_obj_t *frame = lv_obj_create(parent);
    lv_obj_remove_style_all(frame);
    lv_obj_set_scrollable(frame, false);
    lv_obj_set_size(frame, w, h);
    lv_obj_set_style_radius(frame, radius, 0);
    lv_obj_set_style_clip_corner(frame, radius > 0, 0);
    lv_obj_set_style_bg_color(frame, birdy->sunken, 0);
    lv_obj_set_style_bg_opa(frame, LV_OPA_COVER, 0);

    lv_image_dsc_t *img = photo && photo->jpeg && photo->size ? decode(photo, w, h) : NULL;
    if (!img) {
        return frame;
    }

    lv_obj_t *obj = lv_image_create(frame);
    lv_obj_set_clickable(obj, false);
    lv_image_set_src(obj, img);
    lv_obj_add_event_cb(obj, free_image, LV_EVENT_DELETE, img);
    if (img->header.w >= w && img->header.h >= h) {
        /* Big enough, and the frame cuts it: centred across, but from a quarter of the way down
         * rather than half. A bird's head is usually above the middle of its photo, and a centred
         * cut took the Wood-Pigeon's off. */
        lv_obj_align(obj, LV_ALIGN_TOP_MID, 0, -(int32_t)(img->header.h - h) / 4);
    } else {
        lv_obj_set_size(obj, w, h); /* a small thumbnail: scaled up to cover */
        lv_image_set_inner_align(obj, LV_IMAGE_ALIGN_COVER);
    }
    return frame;
}
