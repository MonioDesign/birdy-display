/* Which way up the device is, from the QMI8658 accelerometer, so the screen can turn to match.
 *
 * The case can stand on any edge; the usual way is on the microSD side (turned 90° anticlockwise
 * from USB-C-at-the-bottom), with the USB-C on the right and the speaker grille facing up. Lying
 * flat, the screen stays as it was. The rotation can also be locked. */
#pragma once

#include <stdbool.h>
#include "esp_err.h"
#include "lvgl.h"

/* Used when there's no IMU reading: standing on the microSD side. */
#define ORIENTATION_DEFAULT LV_DISPLAY_ROTATION_270

/* Find the IMU and return the rotation for the way the device is held now (ORIENTATION_DEFAULT if
 * there's no IMU or it is lying flat). Call before display_start(). */
lv_display_rotation_t orientation_init(void);

/* Follow the IMU from now on (after display_start()). */
void orientation_start(void);

/* Lock the screen at `rotation`, or follow the IMU again. */
void orientation_lock(lv_display_rotation_t rotation);
void orientation_follow(void);

/* The accelerometer now, in g. False if there's no IMU. */
bool orientation_read_accel(float *x, float *y, float *z);

/* The rotation a reading asks for, in degrees / 90, or -1 if flat or in between. */
int orientation_rotation_for(float x, float y, float z);
