// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stdint.h>

/* Gain 0..256, 128 is DAC silence. Unity preserves every sample. */
static inline unsigned audio_gain(unsigned percent) {
    return percent >= 100 ? 256 : (percent * 256 + 50) / 100;
}
static inline uint8_t audio_scaled(uint8_t level, unsigned gain) {
    if (gain > 256) gain = 256;
    return (uint8_t)(128 + ((int)level - 128) * (int)gain / 256);
}
/* Convert full-scale signed PCM to unsigned PWM without wraparound. */
static inline uint8_t audio_pcm16(int16_t sample, unsigned percent) {
    if (percent > 100) percent = 100;
    int value = ((int32_t)sample * (int)percent) / 25600;
    return (uint8_t)(128 + (value < -128 ? -128 : value > 127 ? 127 : value));
}
static inline bool audio_level_parse(const char *s, unsigned *level) {
    if (!s || !*s || !level) return false;
    unsigned n = 0;
    while (*s) {
        if (*s < '0' || *s > '9') return false;
        n = n * 10 + (unsigned)(*s++ - '0');
        if (n > 100) return false;
    }
    *level = n;
    return true;
}
