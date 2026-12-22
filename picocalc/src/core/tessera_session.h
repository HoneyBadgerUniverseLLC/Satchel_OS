/* SPDX-License-Identifier: MIT */
#ifndef TG_SESSION_H
#define TG_SESSION_H
#include "tessera_engine.h"
#include <string.h>

#define TG_PATTERN_COUNT 8u
typedef struct {
    const char *name;
    uint8_t width, height;
    uint8_t row[4];
} tg_pattern;
static const tg_pattern tg_patterns[TG_PATTERN_COUNT] = {
    {"Block", 2, 2, {3, 3}},          {"Blinker", 3, 1, {7}},      {"Toad", 4, 2, {14, 7}},
    {"Beacon", 4, 4, {3, 3, 12, 12}}, {"Glider", 3, 3, {2, 4, 7}}, {"LWSS", 5, 4, {18, 1, 17, 15}},
    {"R-pentomino", 3, 3, {6, 3, 2}}, {"Acorn", 7, 3, {2, 8, 115}}};
static inline void tg_pattern_load(tg_grid *g, unsigned pattern) {
    if (pattern >= TG_PATTERN_COUNT) return;
    const tg_pattern *p = &tg_patterns[pattern];
    tg_clear(g);
    for (unsigned y = 0; y < p->height; ++y)
        for (unsigned x = 0; x < p->width; ++x)
            if ((p->row[y] >> x) & 1u)
                tg_set(g, (TG_N - p->width) / 2u + x, (TG_N - p->height) / 2u + y, 1);
}
static inline void tg_rule_text(uint16_t birth, uint16_t survive, char out[22]) {
    unsigned i = 0;
    out[i++] = 'B';
    for (unsigned n = 0; n <= 8; ++n)
        if ((birth >> n) & 1u) out[i++] = (char)('0' + n);
    out[i++] = '/';
    out[i++] = 'S';
    for (unsigned n = 0; n <= 8; ++n)
        if ((survive >> n) & 1u) out[i++] = (char)('0' + n);
    out[i] = 0;
}
#define TG_SAVE_BYTES (20u + TG_BYTES)
static inline void tg_put32(uint8_t *p, uint32_t v) {
    for (unsigned i = 0; i < 4; ++i)
        p[i] = (uint8_t)(v >> (8u * i));
}
static inline uint32_t tg_get32(const uint8_t *p) {
    uint32_t v = 0;
    for (unsigned i = 0; i < 4; ++i)
        v |= (uint32_t)p[i] << (8u * i);
    return v;
}
static inline uint32_t tg_checksum(const uint8_t *p, unsigned len) {
    uint32_t v = 2166136261u;
    for (unsigned i = 0; i < len; ++i)
        v = (v ^ p[i]) * 16777619u;
    return v;
}
/* Versioned fixed-width format: magic, rule masks, wrap and reserved,
   generation, checksum and packed cells. Checksum covers all other bytes. */
static inline void tg_save_encode(const tg_grid *g, uint8_t out[TG_SAVE_BYTES]) {
    memset(out, 0, TG_SAVE_BYTES);
    out[0] = 'T';
    out[1] = 'G';
    out[2] = '0';
    out[3] = '1';
    out[4] = (uint8_t)g->birth;
    out[5] = (uint8_t)(g->birth >> 8);
    out[6] = (uint8_t)g->survive;
    out[7] = (uint8_t)(g->survive >> 8);
    out[8] = g->wrap;
    out[9] = TG_N;
    tg_put32(out + 12, g->generation);
    memcpy(out + 20, g->cells, TG_BYTES);
    tg_put32(out + 16, tg_checksum(out, 16) ^ tg_checksum(out + 20, TG_BYTES));
}
static inline int tg_save_decode(tg_grid *g, const uint8_t *in, unsigned len) {
    if (len != TG_SAVE_BYTES || memcmp(in, "TG01", 4) != 0 || in[8] > 1 || in[9] != TG_N ||
        in[10] || in[11] || in[5] > 1 || in[7] > 1 ||
        tg_get32(in + 16) != (tg_checksum(in, 16) ^ tg_checksum(in + 20, TG_BYTES)))
        return 0;
    tg_clear(g);
    g->birth = (uint16_t)(in[4] | ((uint16_t)in[5] << 8));
    g->survive = (uint16_t)(in[6] | ((uint16_t)in[7] << 8));
    g->wrap = in[8];
    memcpy(g->cells, in + 20, TG_BYTES);
    for (unsigned y = 0; y < TG_N; ++y)
        for (unsigned x = 0; x < TG_N; ++x)
            g->population += tg_get(g, x, y);
    g->generation = tg_get32(in + 12);
    return 1;
}
#endif
