/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>

extern int32_t mapp_main(const mapp_api_t *, int32_t, char **);
static int key_at, tone_count;
static const char *keys = "x";
static void clear(void) {}
static void print(const char *s) { fputs(s, stdout); }
static int32_t key(void) { return keys[key_at] ? (unsigned char)keys[key_at++] : 0; }
static int32_t line(const char *prompt, char *buffer, uint32_t capacity) {
    (void)prompt;
    const char *sample = "sos 2";
    size_t length = strlen(sample);
    if (length >= capacity) length = capacity - 1;
    memcpy(buffer, sample, length);
    buffer[length] = 0;
    return (int32_t)length;
}
static uint32_t caps(void) {
    return MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_AUDIO | MAPP_CAP_TIMER | MAPP_CAP_YIELD;
}
static int32_t tone(int32_t frequency, int32_t duration) {
    assert(frequency == 650 && (duration == 80 || duration == 240));
    ++tone_count;
    return 0;
}
static void sleep_ms(uint32_t milliseconds) { (void)milliseconds; }
static void stop(void) {}
static void yield(void) {}

int main(void) {
    const mapp_api_t api = {
        .size = sizeof(api), .version = 3, .display_clear = clear,
        .display_print = print, .keyboard_read = key, .keyboard_read_line = line,
        .capabilities = caps, .timer_sleep = sleep_ms, .audio_tone = tone,
        .audio_stop = stop, .yield = yield
    };
    assert(mapp_main(&api, 0, 0) == 0);
    assert(tone_count == 14);
    printf("\nPASS Morse Trainer emitted %d tone elements\n", tone_count);
    return 0;
}
