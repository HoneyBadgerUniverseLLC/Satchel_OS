#pragma once
/*
 * audio.h — 4-voice PWM audio on the PicoCalc stereo pins.
 *
 * audio_init() switches the pins to PWM-as-DAC and starts a 16 kHz mixer
 * timer on core 0. After that all calls are non-blocking: a voice starts on
 * the next timer tick and fades per its envelope.
 */

#include <stdint.h>
#include <stdbool.h>
#ifdef SATCHEL_MEDIA
typedef struct {
    uint8_t left, right;
} audio_frame_t;
bool audio_stream_start(audio_frame_t *buffer);
bool audio_stream_start_sized(audio_frame_t *buffer, uint32_t capacity);
bool audio_stream_push(audio_frame_t sample);
uint32_t audio_stream_queued(void);
bool audio_stream_empty(void);
void audio_stream_pause(bool paused);
uint32_t audio_stream_stop(void);
// RP2350 media ring: 1 second of stereo at 16 kHz, allocated only during playback.
#define STREAM_CAPACITY 16384u
#endif

typedef enum {
    AUDIO_WAVE_SQUARE = 0,
    AUDIO_WAVE_TRIANGLE,
    AUDIO_WAVE_NOISE,
} audio_wave_t;

/* Optional system cues and independent volume controls; zero is mute. */
typedef enum { AUDIO_ALERT_REMINDER, AUDIO_ALERT_TIMER, AUDIO_ALERT_BATTERY } audio_alert_t;
void audio_set_preferences(unsigned master, unsigned media, bool alerts);
void audio_alert(audio_alert_t kind);

/* Configure the audio pins and start the mixer timer. Safe to call repeatedly. */
void audio_init(void);

/* Start (or restart) voice 0-3. Volume 0..255; attack/release in ms.
   duration_ms of 0 runs until audio_voice_stop(). Frequencies outside
   20 Hz - 20 kHz are ignored. */
void audio_note(audio_wave_t wave, int freq_hz, int duration_ms, int volume, int attack_ms,
                int release_ms, int voice);

/* Begin the release phase of one voice. */
void audio_voice_stop(int voice);

/* Convenience: square beep on voice 0, matching the legacy behaviour. */
void audio_beep(int freq_hz, int duration_ms);

/* Silence all voices immediately. */
void audio_stop(void);

/* No-op retained for compatibility; the mixer timer drains its own queue. */
void audio_service_poll(void);
