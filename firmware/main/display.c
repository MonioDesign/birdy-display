#include "display.h"

#include <string.h>

#include "bsp/esp-bsp.h"
#include "bsp/display.h"
#include "bsp/touch.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_io.h"
#include "esp_lcd_panel_ops.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "display";

#define H_RES BSP_LCD_H_RES
#define V_RES BSP_LCD_V_RES
#define BUF_LINES 40 /* rows per draw buffer: 480 x 40 x 2 bytes = 37.5 KB */
#define BUF_BYTES (H_RES * BUF_LINES * 2)

static esp_lcd_panel_handle_t s_panel;
static esp_lcd_panel_io_handle_t s_io;
static esp_lcd_touch_handle_t s_touch;
static lv_display_t *s_disp;
static uint8_t *s_rotate_buf;

static uint32_t tick_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

/* The panel's DMA has finished with the buffer: LVGL may draw into it again. */
static bool on_trans_done(esp_lcd_panel_io_handle_t io, esp_lcd_panel_io_event_data_t *edata, void *ctx)
{
    lv_display_flush_ready((lv_display_t *)ctx);
    return false;
}

static void flush_cb(lv_display_t *disp, const lv_area_t *area, uint8_t *px_map)
{
    lv_display_rotation_t rotation = lv_display_get_rotation(disp);
    lv_area_t a = *area;
    const uint8_t *out = px_map;

    if (rotation != LV_DISPLAY_ROTATION_0) {
        const int32_t w = lv_area_get_width(area);
        const int32_t h = lv_area_get_height(area);
        const lv_color_format_t cf = lv_display_get_color_format(disp);
        lv_display_rotate_area(disp, &a);
        lv_draw_rotate(px_map, s_rotate_buf, w, h,
                       lv_draw_buf_width_to_stride(w, cf),
                       lv_draw_buf_width_to_stride(lv_area_get_width(&a), cf),
                       rotation, LV_COLOR_FORMAT_RGB565);
        out = s_rotate_buf;
    }
    esp_lcd_panel_draw_bitmap(s_panel, a.x1, a.y1, a.x2 + 1, a.y2 + 1, out);
}

/* The CO5300 takes windows that start on an even pixel and have an even size. Rounding in
 * LVGL's (logical) coordinates is enough: the panel is 480 square, so rotating keeps parity. */
static void rounder_cb(lv_event_t *e)
{
    lv_area_t *area = lv_event_get_param(e);
    area->x1 &= ~1;
    area->y1 &= ~1;
    area->x2 |= 1;
    area->y2 |= 1;
}

static void touch_read_cb(lv_indev_t *indev, lv_indev_data_t *data)
{
    esp_lcd_touch_point_data_t point;
    uint8_t count = 0;
    esp_lcd_touch_read_data(s_touch);
    if (esp_lcd_touch_get_data(s_touch, &point, &count, 1) == ESP_OK && count > 0) {
        data->point.x = point.x;
        data->point.y = point.y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static void lvgl_task(void *arg)
{
    for (;;) {
        uint32_t wait_ms = lv_timer_handler(); /* takes the LVGL lock itself */
        if (wait_ms < 5) {
            wait_ms = 5;
        } else if (wait_ms > 100) {
            wait_ms = 100;
        }
        vTaskDelay(pdMS_TO_TICKS(wait_ms));
    }
}

esp_err_t display_start(lv_display_rotation_t rotation)
{
    const bsp_display_config_t panel_cfg = {.max_transfer_sz = BUF_BYTES};
    ESP_RETURN_ON_ERROR(bsp_display_new(&panel_cfg, &s_panel, &s_io), TAG, "panel");
    /* Dark until the first frame is drawn, so whatever was in the panel's memory never shows. */
    ESP_RETURN_ON_ERROR(bsp_display_brightness_set(0), TAG, "brightness");

    /* Touch: the controller's axes are mapped to the panel's as the board package does. */
    bsp_display_cfg_t touch_cfg = {.touch_flags = {.swap_xy = 1, .mirror_x = 0, .mirror_y = 1}};
    if (bsp_touch_new(&touch_cfg, &s_touch) != ESP_OK) {
        ESP_LOGW(TAG, "No touch controller found; carrying on without touch");
        s_touch = NULL;
    }

    lv_init();
    lv_tick_set_cb(tick_ms);

    s_disp = lv_display_create(H_RES, V_RES);
    lv_display_set_color_format(s_disp, LV_COLOR_FORMAT_RGB565_SWAPPED); /* the panel is big-endian */

    void *buf1 = heap_caps_malloc(BUF_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    void *buf2 = heap_caps_malloc(BUF_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    s_rotate_buf = heap_caps_malloc(BUF_BYTES, MALLOC_CAP_DMA | MALLOC_CAP_INTERNAL);
    ESP_RETURN_ON_FALSE(buf1 && buf2 && s_rotate_buf, ESP_ERR_NO_MEM, TAG, "draw buffers");
    lv_display_set_buffers(s_disp, buf1, buf2, BUF_BYTES, LV_DISPLAY_RENDER_MODE_PARTIAL);
    lv_display_set_flush_cb(s_disp, flush_cb);
    lv_display_add_event_cb(s_disp, rounder_cb, LV_EVENT_INVALIDATE_AREA, NULL);
    lv_display_set_rotation(s_disp, rotation);

    const esp_lcd_panel_io_callbacks_t cbs = {.on_color_trans_done = on_trans_done};
    ESP_RETURN_ON_ERROR(esp_lcd_panel_io_register_event_callbacks(s_io, &cbs, s_disp), TAG, "io callbacks");

    if (s_touch) {
        lv_indev_t *indev = lv_indev_create();
        lv_indev_set_type(indev, LV_INDEV_TYPE_POINTER);
        lv_indev_set_read_cb(indev, touch_read_cb);
        lv_indev_set_display(indev, s_disp);
        lv_indev_set_long_press_time(indev, 1000); /* press and hold for the settings: a full second */
    }

    xTaskCreatePinnedToCore(lvgl_task, "lvgl", 8192, NULL, 4, NULL, 1);
    return ESP_OK;
}

void display_set_rotation(lv_display_rotation_t rotation)
{
    lv_lock();
    if (lv_display_get_rotation(s_disp) != rotation) {
        ESP_LOGI(TAG, "Rotation %d", (int)rotation * 90);
        lv_display_set_rotation(s_disp, rotation);
    }
    lv_unlock();
}

lv_display_rotation_t display_get_rotation(void)
{
    return lv_display_get_rotation(s_disp);
}

static int s_percent;       /* the brightness setting */
static uint8_t s_dim = 255;  /* how far a change of screen has dimmed it */

/* The CO5300's brightness command (0x51), 0 to 255, sent as the board package does. It shares
 * the bus with the frames, so it's sent under the LVGL lock, between flushes. */
static void send_level(void)
{
    uint8_t level = (uint8_t)((s_percent * 255 / 100) * s_dim / 255);
    lv_lock();
    esp_lcd_panel_io_tx_param(s_io, (0x02 << 24) | (0x51 << 8), &level, 1);
    lv_unlock();
}

void display_set_brightness(int percent)
{
    s_percent = percent < 0 ? 0 : (percent > 100 ? 100 : percent);
    send_level();
}

int display_get_brightness(void)
{
    return s_percent;
}

void display_set_dim(uint8_t dim)
{
    if (dim != s_dim) {
        s_dim = dim;
        send_level();
    }
}
