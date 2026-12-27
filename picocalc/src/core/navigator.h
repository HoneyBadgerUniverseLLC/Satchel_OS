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

/* Gemini uses an absolute URI, not an HTTP request. Keep the local limit
   below the protocol maximum and the shell's input capacity. */
#define NAVIGATOR_GEMINI_URI_MAX 384
#define NAVIGATOR_GEMINI_META_MAX 1024

typedef struct {
    char host[128];
    char uri[NAVIGATOR_GEMINI_URI_MAX];
    uint16_t port;
} navigator_gemini_t;

static inline bool navigator_gemini_parse(const char *url, navigator_gemini_t *out) {
    if (!url || !out || strncmp(url, "gemini://", 9)) return false;
    memset(out, 0, sizeof *out);
    out->port = 1965;
    const char *p = url + 9;
    size_t n = 0;
    while (*p && *p != ':' && *p != '/' && *p != '?') {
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
    if (*p && *p != '/' && *p != '?') return false;
    const char *suffix = p;
    for (; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '%') {
            if (!p[1] || !p[2]) return false;
            int a = navigator_hex(p[1]), b = navigator_hex(p[2]);
            if (a < 0 || b < 0 || a * 16 + b < 32 || a * 16 + b == 127) return false;
            p += 2; /* Preserve URI escapes, never decode onto the wire. */
        } else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                     strchr("-._~!$&'()*+,;=:@/?", c)))
            return false;
    }
    size_t prefix = (size_t)(suffix - url);
    size_t tail = (size_t)(p - suffix);
    bool add_slash = *suffix != '/';
    if (prefix + tail + (add_slash ? 1u : 0u) >= sizeof out->uri) return false;
    memcpy(out->uri, url, prefix);
    if (add_slash) out->uri[prefix++] = '/';
    memcpy(out->uri + prefix, suffix, tail);
    out->uri[prefix + tail] = 0;
    return true;
}

typedef struct {
    unsigned status;
    size_t meta_at;
    size_t meta_len;
    size_t body_at;
} navigator_gemini_reply_t;

/* Validate a complete bounded reply after authenticated TLS shutdown.
   Non-success responses must not carry a body. */
static inline bool navigator_gemini_reply(const char *buf, size_t len,
                                          navigator_gemini_reply_t *out) {
    if (!buf || !out || len < 4 || buf[0] < '1' || buf[0] > '6' || buf[1] < '0' || buf[1] > '9')
        return false;
    unsigned status = (unsigned)(buf[0] - '0') * 10u + (unsigned)(buf[1] - '0');
    size_t start = 2;
    if (buf[2] == ' ') ++start;
    else if (status < 40 || buf[2] != '\r')
        return false;
    for (size_t i = start; i < len && i - start <= NAVIGATOR_GEMINI_META_MAX; ++i) {
        unsigned char c = (unsigned char)buf[i];
        if (c == '\r') {
            if (i + 1 >= len || buf[i + 1] != '\n' || (status < 40 && i == start) ||
                (status / 10 != 2 && i + 2 != len))
                return false;
            *out = (navigator_gemini_reply_t){status, start, i - start, i + 2};
            return true;
        }
        if (c < 32 || c == 127) return false;
    }
    return false;
}

/* Match only complete supported text media types; parameters are display
   metadata, not instructions. No binary content or HTML rendering. */
static inline bool navigator_gemini_text_type(const char *meta, size_t len) {
    const char *types[] = {"text/gemini", "text/plain"};
    for (size_t t = 0; t < sizeof types / sizeof types[0]; ++t) {
        size_t n = strlen(types[t]);
        if (len < n) continue;
        size_t i = 0;
        for (; i < n; ++i) {
            unsigned char c = (unsigned char)meta[i];
            if (c >= 'A' && c <= 'Z') c = (unsigned char)(c + 'a' - 'A');
            if (c != (unsigned char)types[t][i]) break;
        }
        if (i != n) continue;
        while (i < len && meta[i] == ' ')
            ++i;
        if (i == len || meta[i] == ';') return true;
    }
    return false;
}
