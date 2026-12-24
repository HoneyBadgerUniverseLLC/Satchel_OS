// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    char header[2048], meta[256], title[96];
    size_t used;
    uint32_t interval, audio_left, meta_left, meta_used;
    uint64_t body_left;
    bool ready, length_known, title_changed;
} radio_http_t;

static inline char radio_lower(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
}
static inline bool radio_equal(const char *a, const char *b) {
    while (*a && *b && radio_lower(*a) == radio_lower(*b)) {
        ++a;
        ++b;
    }
    return !*a && !*b;
}
static inline bool radio_uint(const char *p, uint64_t max, uint64_t *out) {
    uint64_t n = 0;
    if (!*p) return false;
    while (*p) {
        unsigned d = (unsigned char)*p++ - '0';
        if (d > 9 || d > max || n > (max - d) / 10) return false;
        n = n * 10 + d;
    }
    *out = n;
    return true;
}
static inline bool radio_parse_header(radio_http_t *s) {
    char *line = s->header, *end = strstr(line, "\r\n");
    if (!end) return false;
    *end = 0;
    if (strncmp(line, "HTTP/1.0 200", 12) && strncmp(line, "HTTP/1.1 200", 12) &&
        strncmp(line, "ICY 200", 7))
        return false;
    size_t status_len = !strncmp(line, "ICY ", 4) ? 7 : 12;
    if (line[status_len] && line[status_len] != ' ') return false;
    line = end + 2;
    bool metaint = false, content_type = false, transfer = false, encoding = false;
    while (*line) {
        end = strstr(line, "\r\n");
        if (!end) return false;
        if (end == line) break;
        *end = 0;
        char *value = strchr(line, ':');
        if (!value || value == line) return false;
        *value++ = 0;
        while (*value == ' ' || *value == '\t')
            ++value;
        char *tail = value + strlen(value);
        while (tail > value && (tail[-1] == ' ' || tail[-1] == '\t'))
            *--tail = 0;
        if (radio_equal(line, "icy-metaint")) {
            uint64_t n;
            if (metaint || !radio_uint(value, 1048576, &n) || !n) return false;
            metaint = true;
            s->interval = s->audio_left = (uint32_t)n;
        } else if (radio_equal(line, "Content-Type")) {
            if (content_type) return false;
            content_type = true;
            char *semi = strchr(value, ';');
            if (semi) *semi = 0;
            if (!radio_equal(value, "audio/mpeg") && !radio_equal(value, "audio/mp3")) return false;
        } else if (radio_equal(line, "Transfer-Encoding")) {
            if (transfer || !radio_equal(value, "identity")) return false;
            transfer = true;
        } else if (radio_equal(line, "Content-Encoding")) {
            if (encoding || !radio_equal(value, "identity")) return false;
            encoding = true;
        } else if (radio_equal(line, "Content-Length")) {
            if (s->length_known || !radio_uint(value, UINT64_MAX, &s->body_left)) return false;
            s->length_known = true;
        }
        line = end + 2;
    }
    return true;
}

/* -1 malformed/unsupported, 0 more header, 1 body starts. */
static inline int radio_header_byte(radio_http_t *s, uint8_t b) {
    if (s->ready || s->used >= sizeof s->header - 1 ||
        (b < 32 && b != '\r' && b != '\n' && b != '\t') || b == 127)
        return -1;
    s->header[s->used++] = (char)b;
    s->header[s->used] = 0;
    if (s->used < 4 || memcmp(s->header + s->used - 4, "\r\n\r\n", 4)) return 0;
    if (!radio_parse_header(s)) return -1;
    s->ready = true;
    return 1;
}
static inline void radio_metadata_title(radio_http_t *s) {
    char *p = strstr(s->meta, "StreamTitle='");
    if (!p) return;
    p += 13;
    char *end = strstr(p, "';");
    if (!end) return;
    char title[sizeof s->title] = {0};
    size_t n = (size_t)(end - p);
    if (n >= sizeof title) n = sizeof title - 1;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)p[i];
        title[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    if (strcmp(title, s->title)) {
        memcpy(s->title, title, sizeof title);
        s->title_changed = true;
    }
}
/* 1 MP3 byte, 0 ICY metadata/framing, -1 beyond declared body length. */
static inline int radio_body_byte(radio_http_t *s, uint8_t b) {
    if (!s->ready || (s->length_known && !s->body_left)) return -1;
    if (s->length_known) --s->body_left;
    if (!s->interval) return 1;
    if (s->meta_left) {
        if (s->meta_used < sizeof s->meta - 1) s->meta[s->meta_used++] = (char)b;
        if (!--s->meta_left) {
            s->meta[s->meta_used] = 0;
            radio_metadata_title(s);
            s->audio_left = s->interval;
        }
        return 0;
    }
    if (!s->audio_left) {
        s->meta_left = (uint32_t)b * 16;
        s->meta_used = 0;
        if (!s->meta_left) s->audio_left = s->interval;
        return 0;
    }
    --s->audio_left;
    return 1;
}
typedef struct {
    char host[128], path[256];
    uint16_t port;
} radio_url_t;
/* Explicit plain HTTP only; disallow userinfo, controls, fragments and whitespace. */
static inline bool radio_url_parse(const char *p, radio_url_t *u) {
    if (!p || strncmp(p, "http://", 7)) return false;
    p += 7;
    memset(u, 0, sizeof *u);
    size_t n = 0;
    while (*p && *p != ':' && *p != '/') {
        char c = radio_lower(*p++);
        if (n >= sizeof u->host - 1 ||
            !((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-' || c == '.'))
            return false;
        u->host[n++] = c;
    }
    if (!n || u->host[0] == '.' || u->host[n - 1] == '.') return false;
    u->port = 80;
    if (*p == ':') {
        ++p;
        unsigned port = 0, digits = 0;
        while (*p >= '0' && *p <= '9') {
            if (++digits > 5) return false;
            port = port * 10 + (unsigned)(*p++ - '0');
        }
        if (!digits || !port || port > 65535) return false;
        u->port = (uint16_t)port;
    }
    if (!*p) {
        strcpy(u->path, "/");
        return true;
    }
    if (*p != '/') return false;
    n = 0;
    while (*p) {
        unsigned char c = (unsigned char)*p++;
        if (n >= sizeof u->path - 1 || c <= 32 || c >= 127 || c == '#') return false;
        u->path[n++] = (char)c;
    }
    return true;
}
