/* Playing BirdNET's recordings through the speaker, one at a time.
 *
 * A recording is fetched whole from Birdy into PSRAM (an MP3 of a few seconds, about 100 KB),
 * decoded a frame at a time and written to the ES8311 codec over I2S, in a task of its own. Only the
 * speaker's half of I2S is set up (the board package's would set up the microphones too, and their
 * buffers would come out of the scarce internal RAM), and only when something is first played. */
#pragma once

#include <stdbool.h>

typedef enum {
    AUDIO_IDLE,
    AUDIO_LOADING, /* fetching the recording */
    AUDIO_PLAYING,
} audio_state_t;

/* Start the player's task. Nothing is set up until the first recording. */
void audio_start(void);
/* Play the recording at `url` (Birdy's /api/audio/...), stopping anything playing. */
void audio_play(const char *url);
/* Stop, with a short fade so it doesn't click. Fine to call when nothing is playing. */
void audio_stop(void);
audio_state_t audio_state(void);
/* The last recording asked for couldn't be played: Birdy hadn't got it (a Mac mirroring the Pi's
 * recordings may not have the newest yet), or it wouldn't decode. Not when it was stopped. */
bool audio_failed(void);
/* 0 to 100, for this power-on only. */
void audio_set_volume(int volume);
int audio_volume(void);
