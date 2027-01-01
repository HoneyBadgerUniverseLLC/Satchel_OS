// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "radio_http.h"
#include <stdio.h>
#define RADIO_CAP 20
#define RADIO_FILE_MAX 4550
typedef struct {
    char name[25], url[193];
    bool favorite;
} radio_station_t;
typedef struct {
    radio_station_t station[RADIO_CAP];
    unsigned count, selected, volume;
} radio_library_t;
static inline bool radio_station_valid(const radio_station_t *s) {
    radio_url_t parsed;
    if (!s->name[0] || !s->url[0] || !memchr(s->name, 0, sizeof s->name) ||
        !memchr(s->url, 0, sizeof s->url))
        return false;
    for (const char *p = s->name; *p; ++p)
        if ((unsigned char)*p < 32 || (unsigned char)*p > 126) return false;
    return radio_url_parse(s->url, &parsed);
}
static inline void radio_factory(radio_library_t *l) {
    // No third-party stations are bundled; add authorized stations locally.
    memset(l, 0, sizeof *l);
    l->volume = 70;
}
static inline int radio_encode(const radio_library_t *l, char *out, size_t cap) {
    if (!out || cap < sizeof "RADIO1\t0\t0\n" || l->count > RADIO_CAP ||
        l->selected > l->count || l->volume > 100) return -1;
    int n = snprintf(out, cap, "RADIO1\t%u\t%u\n", l->volume, l->selected);
    if (n < 0 || (size_t)n >= cap) return -1;
    size_t off = n;
    for (unsigned i = 0; i < l->count; i++) {
        const radio_station_t *s = &l->station[i];
        if (!radio_station_valid(s)) return -1;
        n = snprintf(out + off, cap - off, "%u\t%s\t%s\n", s->favorite ? 1 : 0, s->name, s->url);
        if (n < 0 || (size_t)n >= cap - off) return -1;
        off += n;
    }
    return (int)off;
}
// Parsing is transactional at the caller: pass a separate candidate object.
static inline bool radio_decode(radio_library_t *l, char *buf, size_t len) {
    if (!len || len >= RADIO_FILE_MAX || memchr(buf, 0, len) || buf[len - 1] != '\n') return false;
    buf[len] = 0;
    memset(l, 0, sizeof *l);
    char *line = buf, *end = strchr(line, '\n');
    *end = 0;
    if (end > line && end[-1] == '\r') end[-1] = 0;
    if (strncmp(line, "RADIO1\t", 7)) return false;
    char *sep = strchr(line + 7, '\t');
    if (!sep) return false;
    *sep++ = 0;
    uint64_t vol, sel;
    if (!radio_uint(line + 7, 100, &vol) || !radio_uint(sep, RADIO_CAP, &sel)) return false;
    l->volume = vol;
    l->selected = sel;
    line = end + 1;
    while (*line) {
        end = strchr(line, '\n');
        if (!end || l->count == RADIO_CAP) return false;
        *end = 0;
        if (end > line && end[-1] == '\r') end[-1] = 0;
        if ((line[0] != '0' && line[0] != '1') || line[1] != '\t') return false;
        char *name = line + 2, *url = strchr(name, '\t');
        if (!url) return false;
        *url++ = 0;
        if (strlen(name) > 24 || strlen(url) > 192) return false;
        radio_station_t *s = &l->station[l->count++];
        s->favorite = line[0] == '1';
        strcpy(s->name, name);
        strcpy(s->url, url);
        if (!radio_station_valid(s)) return false;
        line = end + 1;
    }
    return l->selected <= l->count;
}
