/* A developer console on the USB serial port, for tools/device.py and idf.py monitor:
 *   screenshot                      the screen as base64 RGB565 (what LVGL draws, before rotation)
 *   rotate 0|90|180|270|auto        lock the rotation, or follow the IMU again
 *   brightness 0-100
 *   accel                           the accelerometer and the rotation it asks for */
#pragma once

void devconsole_start(void);
