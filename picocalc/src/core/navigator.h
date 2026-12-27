#pragma once
/* Satchel Navigator: deliberately limited Gopher URL parsing and framing. */
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

typedef struct {
    char host[128];
    char selector[256];
    uint16_t port;
    char type;
} navigator_gopher_t;

static inline int navigator_hex(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return -1;
}

/* Only explicit text/menu types, DNS-style hosts, and printable selectors.
   Never forward a tab, NUL, CR, LF or any other control character. */
static inline bool navigator_gopher_parse(const char *url, navigator_gopher_t *out) {
    if (!url || !out || strncmp(url, "gopher://", 9)) return false;
    memset(out, 0, sizeof *out);
    out->port = 70;
    out->type = '1';
    const char *p = url + 9;
    size_t n = 0;
    while (*p && *p != ':' && *p != '/') {
        char c = *p++;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-') ||
            n >= sizeof out->host - 1)
            return false;
        out->host[n++] = c;
    }
    if (!n) return false;
    if (*p == ':') {
        unsigned port = 0, digits = 0;
        ++p;
        while (*p >= '0' && *p <= '9') {
            if (++digits > 5) return false;
            port = port * 10u + (unsigned)(*p++ - '0');
        }
        if (!digits || !port || port > 65535u) return false;
        out->port = (uint16_t)port;
    }
    if (!*p) return true;
    if (*p++ != '/') return false;
    if (!*p) return true;
    if (*p != '0' && *p != '1') return false;
    out->type = *p++;
    n = 0;
    while (*p) {
        unsigned char c = (unsigned char)*p++;
        if (c == '%') {
            if (!p[0] || !p[1]) return false;
            int a = navigator_hex(p[0]), b = navigator_hex(p[1]);
            if (a < 0 || b < 0) return false;
            c = (unsigned char)(a * 16 + b);
            p += 2;
        } else if (c <= ' ' || c == '#' || c == '?')
            return false;
        if (c < ' ' || c >= 127 || n >= sizeof out->selector - 1) return false;
        out->selector[n++] = (char)c;
    }
    return true;
}

/* Require the protocol terminator at a line boundary.  Return the
   text length preceding it, or -1 for incomplete/malformed text. */
static inline int navigator_gopher_end(const char *buf, size_t len) {
    if (!buf) return -1;
    for (size_t i = 0; i < len; ++i) {
        if (!buf[i]) return -1;
        if ((i == 0 || buf[i - 1] == '\n') && buf[i] == '.' && len - i >= 3 && buf[i + 1] == '\r' &&
            buf[i + 2] == '\n')
            return (int)i;
    }
    return -1;
}
