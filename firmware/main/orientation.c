#include "orientation.h"

#include <math.h>

#include "bsp/esp-bsp.h"
#include "display.h"
#include "driver/i2c_master.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

static const char *TAG = "orientation";

/* QMI8658 registers (datasheet section 5). */
#define QMI_ADDR_HIGH 0x6B
#define QMI_ADDR_LOW 0x6A
#define QMI_WHO_AM_I 0x00 /* reads 0x05 */
#define QMI_CTRL1 0x02    /* 0x40: auto-increment addresses, little-endian */
#define QMI_CTRL2 0x03    /* accelerometer: full scale [6:4], data rate [3:0] */
#define QMI_CTRL7 0x08    /* sensor enable: bit 0 accelerometer */
#define QMI_AX_L 0x35     /* AX_L, AX_H, AY_L, AY_H, AZ_L, AZ_H */
#define QMI_RESET 0x60    /* write 0xB0 for a soft reset */
#define QMI_ACCEL_2G_31HZ 0x08
#define LSB_PER_G 16384.0f

/* How the accelerometer sits relative to the panel: which of its axes runs along the panel's x
 * (left to right, USB-C at the bottom) and y (top to bottom), and with which sign. Measured on the
 * device with the console's `accel` command (tools/device.py accel):
 *   standing on the microSD edge: x +0.95, y -0.01, z +0.02 g -> rotation 270
 *   standing on the USB-C edge:   x -0.05, y +0.99, z -0.07 g -> rotation 0
 *   lying face up:                x -0.05, y -0.01, z +0.96 g -> flat
 * The IMU's z points out of the screen, so its y points up the screen: the opposite of panel y. */
#define PANEL_X_AXIS 0 /* 0: the IMU's x, 1: its y */
#define PANEL_X_SIGN 1
#define PANEL_Y_AXIS 1
#define PANEL_Y_SIGN (-1)

#define POLL_MS 250
#define STEADY_READS 4    /* a new way up must hold for this many reads (1 s) */
#define TILT_MIN_G 0.55f  /* the edge pointing up must carry at least this much of gravity */
#define TILT_MARGIN_G 0.2f

static i2c_master_dev_handle_t s_imu;
static volatile bool s_locked;

static esp_err_t imu_write(uint8_t reg, uint8_t value)
{
    const uint8_t buf[2] = {reg, value};
    return i2c_master_transmit(s_imu, buf, sizeof(buf), 50);
}

static esp_err_t imu_read(uint8_t reg, uint8_t *buf, size_t len)
{
    return i2c_master_transmit_receive(s_imu, &reg, 1, buf, len, 50);
}

static bool imu_find(void)
{
    i2c_master_bus_handle_t bus = bsp_i2c_get_handle();
    const uint16_t addrs[] = {QMI_ADDR_HIGH, QMI_ADDR_LOW};
    for (size_t i = 0; i < 2; i++) {
        if (i2c_master_probe(bus, addrs[i], 50) != ESP_OK) {
            continue;
        }
        const i2c_device_config_t cfg = {
            .dev_addr_length = I2C_ADDR_BIT_LEN_7,
            .device_address = addrs[i],
            .scl_speed_hz = 400000,
        };
        if (i2c_master_bus_add_device(bus, &cfg, &s_imu) != ESP_OK) {
            return false;
        }
        uint8_t id = 0;
        if (imu_read(QMI_WHO_AM_I, &id, 1) == ESP_OK && id == 0x05) {
            ESP_LOGI(TAG, "QMI8658 at 0x%02X", addrs[i]);
            return true;
        }
        i2c_master_bus_rm_device(s_imu);
        s_imu = NULL;
    }
    return false;
}

bool orientation_read_accel(float *x, float *y, float *z)
{
    uint8_t raw[6];
    if (!s_imu || imu_read(QMI_AX_L, raw, sizeof(raw)) != ESP_OK) {
        return false;
    }
    *x = (int16_t)(raw[0] | raw[1] << 8) / LSB_PER_G;
    *y = (int16_t)(raw[2] | raw[3] << 8) / LSB_PER_G;
    *z = (int16_t)(raw[4] | raw[5] << 8) / LSB_PER_G;
    return true;
}

/* The rotation that puts the screen upright, or -1 if the device is lying flat or in between.
 * The accelerometer reads +1 g along whichever direction points up. */
static int rotation_for(float x, float y, float z)
{
    const float a[2] = {x, y};
    const float up_x = PANEL_X_SIGN * a[PANEL_X_AXIS]; /* > 0: the panel's right edge is up */
    const float up_y = PANEL_Y_SIGN * a[PANEL_Y_AXIS]; /* > 0: the panel's bottom edge is up */
    (void)z;
    if (fabsf(up_x) > TILT_MIN_G && fabsf(up_x) > fabsf(up_y) + TILT_MARGIN_G) {
        return up_x > 0 ? LV_DISPLAY_ROTATION_270 : LV_DISPLAY_ROTATION_90;
    }
    if (fabsf(up_y) > TILT_MIN_G && fabsf(up_y) > fabsf(up_x) + TILT_MARGIN_G) {
        return up_y > 0 ? LV_DISPLAY_ROTATION_180 : LV_DISPLAY_ROTATION_0;
    }
    return -1;
}

/* At rest the accelerometer reads about 1 g in all. Its first samples after power-up read -32768
 * (-2 g) on every axis, and a knock reads more: neither says which way up it is. */
static bool plausible(float x, float y, float z)
{
    const float g = sqrtf(x * x + y * y + z * z);
    return g > 0.7f && g < 1.3f;
}

static int read_rotation(void)
{
    float x, y, z;
    return orientation_read_accel(&x, &y, &z) && plausible(x, y, z) ? rotation_for(x, y, z) : -1;
}

int orientation_rotation_for(float x, float y, float z)
{
    return rotation_for(x, y, z);
}

lv_display_rotation_t orientation_init(void)
{
    if (!imu_find()) {
        ESP_LOGW(TAG, "No QMI8658 found; the screen stays at %d degrees", ORIENTATION_DEFAULT * 90);
        return ORIENTATION_DEFAULT;
    }
    imu_write(QMI_RESET, 0xB0);
    vTaskDelay(pdMS_TO_TICKS(20));
    imu_write(QMI_CTRL1, 0x40);
    imu_write(QMI_CTRL2, QMI_ACCEL_2G_31HZ);
    imu_write(QMI_CTRL7, 0x01);

    /* Wait up to a second for a real sample. */
    float x = 0, y = 0, z = 0;
    for (int i = 0; i < 50; i++) {
        vTaskDelay(pdMS_TO_TICKS(20));
        if (orientation_read_accel(&x, &y, &z) && plausible(x, y, z)) {
            break;
        }
    }
    int rotation = plausible(x, y, z) ? rotation_for(x, y, z) : -1;
    ESP_LOGI(TAG, "accel x=%+.2f y=%+.2f z=%+.2f g: %s", x, y, z,
             rotation < 0 ? "flat, using the default" : "standing");
    return rotation < 0 ? ORIENTATION_DEFAULT : (lv_display_rotation_t)rotation;
}

static void orientation_task(void *arg)
{
    int candidate = -1;
    int steady = 0;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(POLL_MS));
        if (s_locked) {
            continue;
        }
        int rotation = read_rotation();
        if (rotation < 0 || rotation == (int)display_get_rotation()) {
            candidate = -1;
            continue;
        }
        steady = rotation == candidate ? steady + 1 : 1;
        candidate = rotation;
        if (steady >= STEADY_READS) {
            display_set_rotation((lv_display_rotation_t)rotation);
            candidate = -1;
        }
    }
}

void orientation_start(void)
{
    if (s_imu) {
        xTaskCreate(orientation_task, "orientation", 3072, NULL, 2, NULL);
    }
}

void orientation_lock(lv_display_rotation_t rotation)
{
    s_locked = true;
    display_set_rotation(rotation);
}

void orientation_follow(void)
{
    s_locked = false;
}
