/* A developer console on the USB serial port, for tools/device.py and idf.py monitor:
 *   screenshot                      the screen as base64 RGB565 (what LVGL draws, before rotation)
 *   rotate 0|90|180|270|auto        lock the rotation, or follow the IMU again
 *   brightness 0-100
 *   accel                           the accelerometer and the rotation it asks for
 *   screen [name|next|prev]         show a screen, or list them
 *   transition cut|dip              how screens change
 *   birdy                           uptime, why it last restarted, the Wi-Fi, Birdy, memory, the night
 *   message "Words"                 try a message on the message screen (not saved)
 *   night [HH:MM|off]               the clock and when it dims, sleeps and wakes; or pretend it's HH:MM */
#pragma once

void devconsole_start(void);
/* Why the device last restarted, in words: "power on", "crash", "watchdog" and so on. */
const char *devconsole_reset_reason(void);
