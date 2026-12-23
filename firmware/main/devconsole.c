#include "devconsole.h"

#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "audio.h"
#include "birdy.h"
#include "display.h"
#include "esp_console.h"
#include "esp_log.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "lvgl.h"
#include "mbedtls/base64.h"
#include "night.h"
#include "orientation.h"
#include "settings.h"
#include "ui/screens.h"

static const char *TAG = "console";

/* 57 bytes become one 76-character line of base64. */
#define B64_IN 57

const char *devconsole_reset_reason(void)
{
    switch (esp_reset_reason()) {
    case ESP_RST_POWERON:
        return "power on";
    case ESP_RST_SW:
        return "restarted by the firmware";
    case ESP_RST_PANIC:
        return "crash (a core dump is in flash)";
    case ESP_RST_INT_WDT:
    case ESP_RST_TASK_WDT:
    case ESP_RST_WDT:
        return "watchdog: something hung";
    case ESP_RST_BROWNOUT:
        return "brownout: the power dipped";
    case ESP_RST_USB:
        return "over USB (flashing or the serial port)";
    case ESP_RST_DEEPSLEEP:
        return "woke from deep sleep";
    default:
        return "other";
    }
}

static int cmd_birdy(int argc, char **argv)
{
    const int64_t up_s = esp_timer_get_time() / 1000000;
    printf("Up %lldh %02lldm; last restart: %s\n", up_s / 3600, (up_s / 60) % 60, devconsole_reset_reason());
    birdy_print_status();
    night_print_status();
    return 0;
}

/* Screens are built in LVGL's own task, as a touch builds them, not in the console's: its stack
 * (internal RAM, which is scarce) is too small for the bigger screens, and overflowed building the
 * settings screen. So the commands that change the screen hand it over with lv_async_call. */
static char s_message_text[400];

static void message_async(void *unused)
{
    screens_preview_message(s_message_text);
}

static void show_async(void *id)
{
    screens_show((screen_id_t)(intptr_t)id);
}

static void step_async(void *dir)
{
    screens_step((int)(intptr_t)dir);
}

static void sample_async(void *on)
{
    screens_set_sample(on != NULL);
}

/* Try a message's wording on the message screen. Not saved: a tap or a restart forgets it. */
static int cmd_message(int argc, char **argv)
{
    if (argc < 2) {
        printf("usage: message \"Words to try\"\n");
        return 1;
    }
    char text[400] = "";
    for (int i = 1; i < argc; i++) {
        snprintf(text + strlen(text), sizeof(text) - strlen(text), "%s%s", i > 1 ? " " : "", argv[i]);
    }
    lv_lock();
    snprintf(s_message_text, sizeof(s_message_text), "%s", text);
    lv_async_call(message_async, NULL);
    lv_unlock();
    printf("Showing %u characters\n", (unsigned)strlen(text));
    return 0;
}

/* The play button, without a finger: the latest bird's recording on Just heard, or stop it. */
static int cmd_play(int argc, char **argv)
{
    lv_lock();
    if (!screens_playing() && screens_current() != SCREEN_JUST_HEARD) {
        lv_async_call(show_async, (void *)(intptr_t)SCREEN_JUST_HEARD);
        lv_unlock();
        vTaskDelay(pdMS_TO_TICKS(300)); /* built in LVGL's task, then tapped */
        lv_lock();
    }
    const char *said = screens_play_tapped();
    lv_unlock();
    printf("%s\n", said);
    return 0;
}

static int cmd_volume(int argc, char **argv)
{
    if (argc >= 2) {
        audio_set_volume(atoi(argv[1]));
    }
    printf("Volume %d (until the next restart)\n", audio_volume());
    return 0;
}

static int cmd_theme(int argc, char **argv)
{
    static const char *THEMES[] = {"auto", "light", "dark"};
    if (argc >= 2) {
        int t = 0;
        while (t < 3 && strcmp(argv[1], THEMES[t]) != 0) {
            t++;
        }
        if (t == 3) {
            printf("theme auto|light|dark\n");
            return 1;
        }
        lv_lock();
        screens_set_theme((birdy_theme_t)t);
        lv_unlock();
    }
    lv_lock();
    const birdy_theme_t now = screens_theme();
    lv_unlock();
    printf("Theme %s (until the next restart; the settings screen keeps one)\n", THEMES[now]);
    return 0;
}

/* Join another Wi-Fi without the card: saved as if read from one, then a restart to join it.
 * `tools/device.py wifi` asks for the password without showing it; nothing here prints it. */
static int cmd_wifi(int argc, char **argv)
{
    if (argc < 2 || argc > 3) {
        printf("usage: wifi \"Name\" [\"password\"]\n");
        return 1;
    }
    const char *password = argc > 2 ? argv[2] : "";
    const char *wrong = settings_set_wifi(argv[1], password);
    if (wrong) {
        printf("Not saved: %s\n", wrong);
        return 1;
    }
    printf("Saved: a %u-character name, %s. Restarting to join it\n", (unsigned)strlen(argv[1]),
           password[0] ? "with a password" : "open");
    fflush(stdout);
    vTaskDelay(pdMS_TO_TICKS(500));
    esp_restart();
    return 0;
}

static int cmd_night(int argc, char **argv)
{
    if (argc >= 2) {
        const bool real = !strcmp(argv[1], "off");
        if (!night_pretend(real ? NULL : argv[1])) {
            printf("night: a time like 23:10, or off (the clock comes from Birdy, so it must have answered)\n");
            return 1;
        }
    }
    night_print_status();
    return 0;
}

/* Drawn in LVGL's task, as the panel's frames are: drawing the settings screen in the console's
 * smaller stack overflowed it. The console waits for it. */
static SemaphoreHandle_t s_snap_done;
static lv_draw_buf_t *s_snap;

static void snapshot_async(void *unused)
{
    s_snap = lv_snapshot_take(lv_screen_active(), LV_COLOR_FORMAT_RGB565);
    xSemaphoreGive(s_snap_done);
}

static int cmd_screenshot(int argc, char **argv)
{
    if (!s_snap_done) {
        s_snap_done = xSemaphoreCreateBinary();
    }
    lv_lock();
    lv_async_call(snapshot_async, NULL);
    lv_unlock();
    xSemaphoreTake(s_snap_done, portMAX_DELAY); /* LVGL's task runs every few milliseconds */
    lv_draw_buf_t *snap = s_snap;
    s_snap = NULL;
    if (!snap) {
        printf("screenshot: out of memory\n");
        return 1;
    }
    const uint32_t w = snap->header.w, h = snap->header.h, stride = snap->header.stride;
    printf("-----BEGIN SCREENSHOT %" PRIu32 "x%" PRIu32 " RGB565LE-----\n", w, h);
    /* Row by row, so stride padding is never sent. */
    uint8_t chunk[B64_IN];
    size_t held = 0;
    unsigned char line[80];
    unsigned lines = 0;
    for (uint32_t y = 0; y < h; y++) {
        const uint8_t *row = snap->data + y * stride;
        for (uint32_t i = 0; i < w * 2; i++) {
            chunk[held++] = row[i];
            if (held == B64_IN || (y == h - 1 && i == w * 2 - 1)) {
                size_t out = 0;
                mbedtls_base64_encode(line, sizeof(line), &out, chunk, held);
                line[out] = 0;
                printf("%s\n", line);
                held = 0;
                if (++lines % 32 == 0) {
                    vTaskDelay(1); /* let the idle task run, or the watchdog fires mid-transfer */
                }
            }
        }
    }
    printf("-----END SCREENSHOT-----\n");
    lv_draw_buf_destroy(snap);
    return 0;
}

static int cmd_rotate(int argc, char **argv)
{
    if (argc != 2) {
        printf("usage: rotate 0|90|180|270|auto\n");
        return 1;
    }
    if (strcmp(argv[1], "auto") == 0) {
        orientation_follow();
        printf("rotation follows the IMU\n");
        return 0;
    }
    int degrees = atoi(argv[1]);
    if (degrees % 90 != 0 || degrees < 0 || degrees > 270) {
        printf("rotate: 0, 90, 180, 270 or auto\n");
        return 1;
    }
    orientation_lock((lv_display_rotation_t)(degrees / 90));
    printf("rotation locked at %d\n", degrees);
    return 0;
}

static int cmd_sample(int argc, char **argv)
{
    if (argc < 2 || (strcmp(argv[1], "on") != 0 && strcmp(argv[1], "off") != 0)) {
        printf("sample on|off\n");
        return 1;
    }
    lv_lock();
    lv_async_call(sample_async, argv[1][1] == 'n' ? (void *)1 : NULL);
    lv_unlock();
    printf("%s\n", argv[1][1] == 'n' ? "Showing the sample data (until \"sample off\" or a restart)" : "Showing Birdy's data");
    return 0;
}

static int cmd_screen(int argc, char **argv)
{
    if (argc < 2) {
        printf("Showing %s. Screens:", screens_name(screens_current()));
        for (int i = 0; i < SCREEN_COUNT; i++) {
            printf(" %s", screens_name(i));
        }
        printf(" (and next, prev)\n");
        return 0;
    }
    lv_lock();
    bool ok = true;
    if (strcmp(argv[1], "next") == 0 || strcmp(argv[1], "prev") == 0) {
        lv_async_call(step_async, (void *)(intptr_t)(argv[1][0] == 'n' ? 1 : -1));
    } else {
        int id = 0;
        while (id < SCREEN_COUNT && strcmp(argv[1], screens_name(id)) != 0) {
            id++;
        }
        ok = id < SCREEN_COUNT;
        if (ok) {
            lv_async_call(show_async, (void *)(intptr_t)id);
        }
    }
    lv_unlock();
    if (!ok) {
        printf("No screen called %s\n", argv[1]);
        return 1;
    }
    return 0;
}

static int cmd_transition(int argc, char **argv)
{
    if (argc >= 2 && (strcmp(argv[1], "cut") == 0 || strcmp(argv[1], "dip") == 0)) {
        lv_lock();
        screens_set_dip(argv[1][0] == 'd');
        lv_unlock();
    } else if (argc >= 2) {
        printf("transition cut|dip\n");
        return 1;
    }
    printf("Screens change with a %s\n", screens_get_dip() ? "dip through black" : "straight cut");
    return 0;
}

static int cmd_brightness(int argc, char **argv)
{
    if (argc != 2) {
        printf("usage: brightness 0-100\n");
        return 1;
    }
    display_set_brightness(atoi(argv[1]));
    return 0;
}

static int cmd_accel(int argc, char **argv)
{
    float x, y, z;
    if (!orientation_read_accel(&x, &y, &z)) {
        printf("accel: no IMU\n");
        return 1;
    }
    int rotation = orientation_rotation_for(x, y, z);
    printf("accel x=%+.2f y=%+.2f z=%+.2f g, asks for rotation %s%d, showing %d\n", x, y, z,
           rotation < 0 ? "none (flat) " : "", rotation < 0 ? 0 : rotation * 90,
           (int)display_get_rotation() * 90);
    return 0;
}

void devconsole_start(void)
{
    esp_console_repl_t *repl = NULL;
    esp_console_repl_config_t repl_cfg = ESP_CONSOLE_REPL_CONFIG_DEFAULT();
    repl_cfg.prompt = "birdy>";
    repl_cfg.task_stack_size = 6144;
    repl_cfg.max_cmdline_length = 512; /* room for a whole message to try */
    esp_console_dev_usb_serial_jtag_config_t dev_cfg = ESP_CONSOLE_DEV_USB_SERIAL_JTAG_CONFIG_DEFAULT();
    if (esp_console_new_repl_usb_serial_jtag(&dev_cfg, &repl_cfg, &repl) != ESP_OK) {
        ESP_LOGW(TAG, "No console");
        return;
    }

    const esp_console_cmd_t cmds[] = {
        {.command = "screenshot", .help = "The screen as base64 RGB565", .func = cmd_screenshot},
        {.command = "rotate", .help = "rotate 0|90|180|270|auto", .func = cmd_rotate},
        {.command = "screen", .help = "screen [name|next|prev]: show a screen, or list them", .func = cmd_screen},
        {.command = "sample", .help = "sample on|off: the sample data instead of Birdy's, for pictures",
         .func = cmd_sample},
        {.command = "transition", .help = "transition [cut|dip]: how screens change", .func = cmd_transition},
        {.command = "brightness", .help = "brightness 0-100", .func = cmd_brightness},
        {.command = "accel", .help = "The accelerometer and the rotation it asks for", .func = cmd_accel},
        {.command = "birdy", .help = "The Wi-Fi, Birdy's address and what it last said", .func = cmd_birdy},
        {.command = "message", .help = "message \"Words\": try a message on the message screen (not saved)",
         .func = cmd_message},
        {.command = "play", .help = "Play the latest bird's recording, or stop it (the play button)",
         .func = cmd_play},
        {.command = "volume", .help = "volume [0-100]: the speaker, until the next restart", .func = cmd_volume},
        {.command = "theme", .help = "theme [auto|light|dark]: the colours, until the next restart", .func = cmd_theme},
        {.command = "wifi", .help = "wifi \"Name\" [\"password\"]: join another Wi-Fi (a card still wins)",
         .func = cmd_wifi},
        {.command = "night", .help = "night [HH:MM|off]: the clock and the night, or pretend it's HH:MM",
         .func = cmd_night},
    };
    for (size_t i = 0; i < sizeof(cmds) / sizeof(cmds[0]); i++) {
        esp_console_cmd_register(&cmds[i]);
    }
    esp_console_register_help_command();
    esp_console_start_repl(repl);
}
