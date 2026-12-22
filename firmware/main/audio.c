#include "audio.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "birdy.h"
#include "bsp/esp32_s3_touch_amoled_2_16.h"
#include "driver/i2s_std.h"
#include "esp_audio_dec_default.h"
#include "esp_audio_simple_dec.h"
#include "esp_audio_simple_dec_default.h"
#include "esp_codec_dev.h"
#include "esp_codec_dev_defaults.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/semphr.h"
#include "freertos/task.h"

static const char *TAG = "audio";

#define MAX_RECORDING (2 * 1024 * 1024) /* BirdNET's clips are seconds long: about 100 KB */
#define URL_MAX 512
#define FADE_IN_MS 10                   /* clips start mid-sound: ease in rather than click */

static TaskHandle_t s_task;
static SemaphoreHandle_t s_mutex;      /* guards s_want and s_stop together */
static char s_want[URL_MAX];           /* the recording to play next, or "" */
static volatile bool s_stop;           /* stop what's playing (or about to be) */
static volatile audio_state_t s_state;
static volatile bool s_failed;
static volatile int s_volume = 70; /* main.c sets the saved one */
/* The speaker, set up for each recording and taken down after: idle, it costs no internal RAM */
static esp_codec_dev_handle_t s_speaker;
static i2s_chan_handle_t s_tx;
static const audio_codec_data_if_t *s_data_if;
static const audio_codec_ctrl_if_t *s_ctrl_if;
static const audio_codec_gpio_if_t *s_gpio_if;
static const audio_codec_if_t *s_codec_if;

/* `closed`: the codec was opened and closed, which turned the I2S channel off already. */
static void speaker_free(bool closed)
{
    if (s_speaker) {
        esp_codec_dev_delete(s_speaker);
    }
    if (s_codec_if) {
        audio_codec_delete_codec_if(s_codec_if);
    }
    if (s_ctrl_if) {
        audio_codec_delete_ctrl_if(s_ctrl_if);
    }
    if (s_gpio_if) {
        audio_codec_delete_gpio_if(s_gpio_if);
    }
    if (s_data_if) {
        audio_codec_delete_data_if(s_data_if);
    }
    if (s_tx) {
        if (!closed) {
            i2s_channel_disable(s_tx); /* on since speaker_init() */
        }
        i2s_del_channel(s_tx);
    }
    s_speaker = NULL;
    s_codec_if = NULL;
    s_ctrl_if = NULL;
    s_gpio_if = NULL;
    s_data_if = NULL;
    s_tx = NULL;
}

/* The speaker: I2S transmit only (no microphones), and the ES8311 with its amplifier, as the board
 * package's bsp_audio_codec_speaker_init() sets it up. */
static esp_codec_dev_handle_t speaker_init(void)
{
    if (bsp_i2c_init() != ESP_OK) {
        return NULL;
    }
    i2s_chan_config_t chan = I2S_CHANNEL_DEFAULT_CONFIG(CONFIG_BSP_I2S_NUM, I2S_ROLE_MASTER);
    chan.auto_clear = true; /* silence when nothing's written, not the last buffer again */
    if (i2s_new_channel(&chan, &s_tx, NULL) != ESP_OK) {
        s_tx = NULL;
        return NULL;
    }
    i2s_chan_handle_t tx = s_tx;
    const i2s_std_config_t std = {
        .clk_cfg = I2S_STD_CLK_DEFAULT_CONFIG(48000),
        .slot_cfg = I2S_STD_PHILIPS_SLOT_DEFAULT_CONFIG(I2S_DATA_BIT_WIDTH_16BIT, I2S_SLOT_MODE_MONO),
        .gpio_cfg = {
            .mclk = BSP_I2S_MCLK,
            .bclk = BSP_I2S_SCLK,
            .ws = BSP_I2S_LCLK,
            .dout = BSP_I2S_DOUT,
            .din = I2S_GPIO_UNUSED,
        },
    };
    if (i2s_channel_init_std_mode(tx, &std) != ESP_OK || i2s_channel_enable(tx) != ESP_OK) {
        return NULL;
    }
    audio_codec_i2s_cfg_t i2s_cfg = {.port = CONFIG_BSP_I2S_NUM, .tx_handle = tx};
    audio_codec_i2c_cfg_t i2c_cfg = {
        .port = BSP_I2C_NUM,
        .addr = ES8311_CODEC_DEFAULT_ADDR,
        .bus_handle = bsp_i2c_get_handle(),
    };
    s_data_if = audio_codec_new_i2s_data(&i2s_cfg);
    s_ctrl_if = audio_codec_new_i2c_ctrl(&i2c_cfg);
    s_gpio_if = audio_codec_new_gpio();
    if (!s_data_if || !s_ctrl_if || !s_gpio_if) {
        return NULL;
    }
    es8311_codec_cfg_t es8311 = {
        .ctrl_if = s_ctrl_if,
        .gpio_if = s_gpio_if,
        .codec_mode = ESP_CODEC_DEV_WORK_MODE_DAC,
        .pa_pin = BSP_POWER_AMP_IO,
        .use_mclk = true,
        .hw_gain = {.pa_voltage = 5.0, .codec_dac_voltage = 3.3},
    };
    s_codec_if = es8311_codec_new(&es8311);
    if (!s_codec_if) {
        return NULL;
    }
    esp_codec_dev_cfg_t dev = {.dev_type = ESP_CODEC_DEV_TYPE_OUT, .codec_if = s_codec_if, .data_if = s_data_if};
    return esp_codec_dev_new(&dev);
}

/* Fetch, decode and play one recording, a frame (1152 samples) at a time, until it ends or s_stop. */
static void play(const char *url)
{
    char *mp3 = NULL;
    size_t len = 0;
    s_failed = true; /* until a sound comes out, or it's stopped */
    const int status = birdy_get(url, &mp3, &len, MAX_RECORDING, 15000);
    if (status != 200) {
        ESP_LOGW(TAG, "No recording from Birdy: HTTP %d", status);
        return;
    }
    if (s_stop) {
        s_failed = false;
        free(mp3);
        return;
    }
    if (!(s_speaker = speaker_init())) {
        ESP_LOGE(TAG, "The speaker didn't start");
    }
    /* The MP3 decoder, registered only while it's needed: its tables are in internal RAM */
    esp_audio_dec_register_default();
    esp_audio_simple_dec_register_default();
    esp_audio_simple_dec_cfg_t cfg = {.dec_type = ESP_AUDIO_SIMPLE_DEC_TYPE_MP3};
    esp_audio_simple_dec_handle_t dec = NULL;
    uint32_t cap = 1152 * 2 * sizeof(int16_t);
    uint8_t *pcm = heap_caps_malloc(cap, MALLOC_CAP_SPIRAM);
    if (!s_speaker || !pcm || esp_audio_simple_dec_open(&cfg, &dec) != ESP_AUDIO_ERR_OK) {
        heap_caps_free(pcm);
        free(mp3);
        esp_audio_simple_dec_unregister_default();
        esp_audio_dec_unregister_default();
        speaker_free(false);
        return;
    }

    esp_audio_simple_dec_raw_t raw = {.buffer = (uint8_t *)mp3, .len = len, .eos = true};
    bool open = false;
    int channels = 1, volume = -1;
    uint32_t rate = 0, eased = 0;
    uint64_t samples = 0;
    while (raw.len > 0) {
        esp_audio_simple_dec_out_t out = {.buffer = pcm, .len = cap};
        const esp_audio_err_t ret = esp_audio_simple_dec_process(dec, &raw, &out);
        if (ret == ESP_AUDIO_ERR_BUFF_NOT_ENOUGH) {
            uint8_t *grown = heap_caps_realloc(pcm, out.needed_size, MALLOC_CAP_SPIRAM);
            if (!grown) {
                break;
            }
            pcm = grown;
            cap = out.needed_size;
            continue;
        }
        if (ret != ESP_AUDIO_ERR_OK || (!raw.consumed && !out.decoded_size)) {
            if (ret != ESP_AUDIO_ERR_OK) {
                ESP_LOGW(TAG, "Can't decode the recording (%d)", (int)ret);
            }
            break;
        }
        raw.len -= raw.consumed;
        raw.buffer += raw.consumed;
        if (!out.decoded_size) {
            continue;
        }
        if (!open) {
            esp_audio_simple_dec_info_t info = {0};
            esp_audio_simple_dec_get_info(dec, &info);
            if (info.bits_per_sample != 16 || info.channel < 1 || info.channel > 2) {
                ESP_LOGW(TAG, "Can't play %u-bit audio in %u channels", info.bits_per_sample, info.channel);
                break;
            }
            channels = info.channel;
            rate = info.sample_rate;
            /* One channel: the speaker is mono, and it halves what the DMA buffers hold */
            esp_codec_dev_sample_info_t fs = {.bits_per_sample = 16, .channel = 1, .sample_rate = rate};
            if (esp_codec_dev_open(s_speaker, &fs) != ESP_CODEC_DEV_OK) {
                ESP_LOGE(TAG, "The speaker won't play %lu Hz", (unsigned long)rate);
                break;
            }
            open = true;
            s_state = AUDIO_PLAYING;
        }
        if (volume != s_volume) {
            volume = s_volume;
            esp_codec_dev_set_out_vol(s_speaker, volume);
        }
        int16_t *s = (int16_t *)out.buffer;
        const uint32_t n = out.decoded_size / sizeof(int16_t) / (uint32_t)channels;
        if (channels == 2) { /* both microphones into one speaker */
            for (uint32_t i = 0; i < n; i++) {
                s[i] = (int16_t)(((int32_t)s[2 * i] + s[2 * i + 1]) / 2);
            }
        }
        const uint32_t ease = rate * FADE_IN_MS / 1000;
        for (uint32_t i = 0; i < n && eased < ease; i++, eased++) {
            s[i] = (int16_t)((int32_t)s[i] * (int32_t)eased / (int32_t)ease);
        }
        const bool last = s_stop;
        if (last) { /* fade this frame out (24 ms at 48 kHz) rather than cut it */
            for (uint32_t i = 0; i < n; i++) {
                s[i] = (int16_t)((int32_t)s[i] * (int32_t)(n - i) / (int32_t)n);
            }
        }
        esp_codec_dev_write(s_speaker, s, (int)(n * sizeof(int16_t)));
        samples += n;
        s_failed = false;
        if (last) {
            break;
        }
    }
    if (open) {
        esp_codec_dev_close(s_speaker); /* the amplifier off too: no hiss between birds */
        ESP_LOGI(TAG, "Played %.1f s at %lu Hz%s", rate ? (double)samples / rate : 0.0, (unsigned long)rate,
                 s_stop ? ", stopped" : "");
    }
    esp_audio_simple_dec_close(dec);
    esp_audio_simple_dec_unregister_default();
    esp_audio_dec_unregister_default();
    heap_caps_free(pcm);
    free(mp3);
    speaker_free(open);
}

static void task(void *arg)
{
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        char url[URL_MAX];
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        snprintf(url, sizeof(url), "%s", s_want);
        s_want[0] = '\0';
        s_stop = false;
        xSemaphoreGive(s_mutex);
        if (url[0]) {
            play(url);
        }
        xSemaphoreTake(s_mutex, portMAX_DELAY);
        if (!s_want[0]) {
            s_state = AUDIO_IDLE; /* unless another is waiting: then it's still loading */
        }
        xSemaphoreGive(s_mutex);
    }
}

void audio_start(void)
{
    s_mutex = xSemaphoreCreateMutex();
    /* Above LVGL, so a screen being drawn can't starve the 30 ms the I2S buffers hold. Its stack
     * is in PSRAM, which is fine as it never writes to flash. */
    if (!s_mutex ||
        xTaskCreatePinnedToCoreWithCaps(task, "audio", 8 * 1024, NULL, 6, &s_task, 1, MALLOC_CAP_SPIRAM) != pdPASS) {
        ESP_LOGE(TAG, "No audio task");
        s_task = NULL;
    }
}

void audio_play(const char *url)
{
    if (!s_task) {
        return;
    }
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    snprintf(s_want, sizeof(s_want), "%s", url);
    s_stop = true; /* whatever's playing: this one instead */
    s_state = AUDIO_LOADING;
    xSemaphoreGive(s_mutex);
    xTaskNotifyGive(s_task);
}

void audio_stop(void)
{
    if (!s_task) {
        return;
    }
    xSemaphoreTake(s_mutex, portMAX_DELAY);
    s_want[0] = '\0';
    s_stop = true;
    xSemaphoreGive(s_mutex);
}

audio_state_t audio_state(void)
{
    return s_state;
}

bool audio_failed(void)
{
    return s_failed;
}

void audio_set_volume(int volume)
{
    s_volume = volume < 0 ? 0 : volume > 100 ? 100 : volume;
}

int audio_volume(void)
{
    return s_volume;
}
