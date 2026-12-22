/* SPDX-License-Identifier: MIT */
#ifndef TG_ENGINE_H
#define TG_ENGINE_H
#include <stdint.h>
#define TG_N 64u
#define TG_BYTES (TG_N * TG_N / 8u)
typedef struct {
    uint8_t cells[TG_BYTES], next[TG_BYTES];
    uint32_t generation, population;
    uint16_t birth, survive;
    uint8_t wrap;
} tg_grid;
static inline unsigned tg_get(const tg_grid *g, unsigned x, unsigned y) {
    if (x >= TG_N || y >= TG_N) return 0;
    unsigned i = y * TG_N + x;
    return (g->cells[i >> 3] >> (i & 7u)) & 1u;
}
static inline void tg_set(tg_grid *g, unsigned x, unsigned y, unsigned v) {
    if (x >= TG_N || y >= TG_N) return;
    unsigned i = y * TG_N + x, old = tg_get(g, x, y);
    v = !!v;
    if (v) g->cells[i >> 3] |= (uint8_t)(1u << (i & 7u));
    else
        g->cells[i >> 3] &= (uint8_t)~(1u << (i & 7u));
    if (v > old) ++g->population;
    else if (v < old)
        --g->population;
}
static inline void tg_clear(tg_grid *g) {
    for (unsigned i = 0; i < TG_BYTES; ++i)
        g->cells[i] = g->next[i] = 0;
    g->generation = g->population = 0;
}
static inline void tg_rule(tg_grid *g, unsigned r) {
    g->birth = (uint16_t)(r == 1 ? 72u : r == 2 ? 4u : 8u);
    g->survive = (uint16_t)(r == 2 ? 0u : 12u);
}
static inline void tg_random(tg_grid *g, uint32_t seed) {
    tg_clear(g);
    if (!seed) seed = 1;
    for (unsigned y = 0; y < TG_N; ++y)
        for (unsigned x = 0; x < TG_N; ++x) {
            seed ^= seed << 13;
            seed ^= seed >> 17;
            seed ^= seed << 5;
            tg_set(g, x, y, (seed & 3u) == 0);
        }
}
static inline void tg_step(tg_grid *g) {
    unsigned pop = 0;
    for (unsigned i = 0; i < TG_BYTES; ++i)
        g->next[i] = 0;
    for (unsigned y = 0; y < TG_N; ++y)
        for (unsigned x = 0; x < TG_N; ++x) {
            unsigned n = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) {
                    if (!dx && !dy) continue;
                    unsigned xx = x + (unsigned)dx, yy = y + (unsigned)dy;
                    if (g->wrap) {
                        xx &= TG_N - 1u;
                        yy &= TG_N - 1u;
                    }
                    n += tg_get(g, xx, yy);
                }
            unsigned alive = ((tg_get(g, x, y) ? g->survive : g->birth) >> n) & 1u;
            unsigned i = y * TG_N + x;
            if (alive) {
                g->next[i >> 3] |= (uint8_t)(1u << (i & 7u));
                ++pop;
            }
        }
    for (unsigned i = 0; i < TG_BYTES; ++i)
        g->cells[i] = g->next[i];
    g->population = pop;
    ++g->generation;
}
#define TG_TRACK_LIMIT 4u
typedef struct {
    uint8_t frames[TG_TRACK_LIMIT][TG_BYTES];
    uint32_t populations[TG_TRACK_LIMIT];
    uint8_t next, count, period;
    int8_t dx, dy;
} tg_tracker;
static inline void tg_track_store(tg_tracker *t, const tg_grid *g) {
    for (unsigned i = 0; i < TG_BYTES; ++i)
        t->frames[t->next][i] = g->cells[i];
    t->populations[t->next] = g->population;
    t->next = (uint8_t)((t->next + 1u) % TG_TRACK_LIMIT);
    if (t->count < TG_TRACK_LIMIT) ++t->count;
}
static inline void tg_track_reset(tg_tracker *t, const tg_grid *g) {
    t->next = t->count = t->period = 0;
    t->dx = t->dy = 0;
    tg_track_store(t, g);
}
/* Compare packed rows. dx=+1 moves source bits right on screen. */
static inline int tg_track_match(const uint8_t *src, const uint8_t *dst, int dx, int dy) {
    for (unsigned y = 0; y < TG_N; ++y) {
        unsigned sy = (y + (unsigned)(TG_N - dy)) & (TG_N - 1u);
        for (unsigned b = 0; b < TG_N / 8u; ++b) {
            unsigned off = sy * (TG_N / 8u), v = src[off + b];
            if (dx == 1)
                v = ((v << 1) & 255u) | (src[off + ((b + TG_N / 8u - 1u) % (TG_N / 8u))] >> 7);
            else if (dx == -1)
                v = (v >> 1) | ((src[off + ((b + 1u) % (TG_N / 8u))] & 1u) << 7);
            if (v != dst[y * (TG_N / 8u) + b]) return 0;
        }
    }
    return 1;
}
static inline unsigned tg_track_observe(tg_tracker *t, const tg_grid *g) {
    /* shortest squared displacement, signed x/y tie break; zero first */
    static const int8_t shifts[9][2] = {{0, 0},   {-1, 0}, {0, -1}, {0, 1}, {1, 0},
                                        {-1, -1}, {-1, 1}, {1, -1}, {1, 1}};
    t->period = 0;
    t->dx = t->dy = 0;
    for (unsigned p = 1; p <= t->count && !t->period; ++p) {
        unsigned i = (t->next + TG_TRACK_LIMIT - p) % TG_TRACK_LIMIT;
        if (t->populations[i] != g->population) continue;
        for (unsigned k = 0; k < (g->wrap ? 9u : 1u); ++k) {
            if (tg_track_match(t->frames[i], g->cells, shifts[k][0], shifts[k][1])) {
                t->period = (uint8_t)p;
                t->dx = shifts[k][0];
                t->dy = shifts[k][1];
                break;
            }
        }
    }
    tg_track_store(t, g);
    return t->period;
}
#endif
