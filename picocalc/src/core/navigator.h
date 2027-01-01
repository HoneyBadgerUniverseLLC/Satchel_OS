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

/* Bounded, RAM-only link directory. Untrusted labels are display text, never
   shell commands. Every destination is revalidated by its protocol reader. */
#define NAVIGATOR_LINK_MAX 12
#define NAVIGATOR_LABEL_MAX 40

typedef struct {
    char target[NAVIGATOR_GEMINI_URI_MAX];
    char label[NAVIGATOR_LABEL_MAX];
} navigator_link_t;

typedef struct {
    unsigned count;
    navigator_link_t entries[NAVIGATOR_LINK_MAX];
} navigator_links_t;

static inline bool navigator_link_https(const char *uri) {
    if (!uri || strncmp(uri, "https://", 8) || strchr(uri, '@') || strchr(uri, '?') ||
        strchr(uri, '#'))
        return false;
    const char *p = uri + 8;
    const char *host = p;
    while ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
           *p == '.' || *p == '-')
        ++p;
    if (p == host || p - host >= 128) return false;
    if (!strncmp(p, ":443", 4)) p += 4;
    if (*p && *p != '/') return false;
    if (strlen(p) >= 256) return false;
    for (; *p; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c == '%') {
            if (!p[1] || !p[2]) return false;
            int a = navigator_hex(p[1]), b = navigator_hex(p[2]);
            if (a < 0 || b < 0 || a * 16 + b < 32 || a * 16 + b == 127) return false;
            p += 2;
        } else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                     strchr("-._~!$&'()*+,;=:/", c)))
            return false;
    }
    return true;
}

static inline bool navigator_link_valid(const char *uri) {
    if (!uri) return false;
    size_t len = strlen(uri);
    if (len >= NAVIGATOR_GEMINI_URI_MAX) return false;
    if (len >= 9 && memcmp(uri, "gemini://", 9) == 0) {
        navigator_gemini_t g;
        return navigator_gemini_parse(uri, &g);
    }
    if (len >= 9 && memcmp(uri, "gopher://", 9) == 0) {
        navigator_gopher_t g;
        return navigator_gopher_parse(uri, &g);
    }
    return navigator_link_https(uri);
}

/* Resolve a bounded Gemini URI reference without DNS or other side effects.
   Relative paths and queries keep the original authority; network-path
   references, fragments and other schemes are deliberately unsupported. */
static inline bool navigator_link_resolve(const char *base, const char *ref, size_t len,
                                          char out[NAVIGATOR_GEMINI_URI_MAX]) {
    if (!ref || !out || !len || len >= NAVIGATOR_GEMINI_URI_MAX) return false;
    char target[NAVIGATOR_GEMINI_URI_MAX];
    for (size_t i = 0; i < len; ++i)
        if ((unsigned char)ref[i] <= 32 || (unsigned char)ref[i] >= 127 || ref[i] == '#')
            return false;
    memcpy(target, ref, len);
    target[len] = 0;
    if (navigator_link_valid(target)) {
        memcpy(out, target, len + 1);
        return true;
    }
    if (!base || !strncmp(target, "//", 2)) return false;
    /* A colon before the first slash/query is a scheme, not a relative path. */
    size_t first = strcspn(target, "/?");
    if (memchr(target, ':', first)) return false;
    navigator_gemini_t g;
    if (!navigator_gemini_parse(base, &g)) return false;
    const char *path = strchr(g.uri + 9, '/');
    if (!path) return false;
    const char *query = strchr(path, '?');
    const char *path_end = query ? query : g.uri + strlen(g.uri);
    size_t prefix = (size_t)(path - g.uri);
    size_t keep = prefix;
    if (target[0] == '?') keep = (size_t)(path_end - g.uri);
    else if (target[0] != '/') {
        const char *last = path_end;
        while (last > path && last[-1] != '/')
            --last;
        keep = (size_t)(last - g.uri);
    }
    if (keep + len >= NAVIGATOR_GEMINI_URI_MAX) return false;
    memcpy(out, g.uri, keep);
    memcpy(out + keep, target, len + 1);
    /* Remove literal dot segments before the query. Preserve URI escapes
       and the authority, and never climb above the origin root. */
    char *p = out + prefix;
    while (*p && *p != '?') {
        if (*p != '/') return false;
        size_t seg = strcspn(p + 1, "/?");
        char *end = p + 1 + seg;
        if (seg == 1 && p[1] == '.') {
            if (*end == '/') memmove(p, end, strlen(end) + 1);
            else
                memmove(p + 1, end, strlen(end) + 1);
        } else if (seg == 2 && p[1] == '.' && p[2] == '.') {
            char *prev = p;
            while (prev > out + prefix && *--prev != '/') {
            }
            if (*end == '/') memmove(prev, end, strlen(end) + 1);
            else
                memmove(prev + 1, end, strlen(end) + 1);
            p = prev;
        } else
            p = end;
        if (*p == '/' && !p[1]) break;
    }
    return navigator_link_valid(out);
}

static inline int navigator_link_add(navigator_links_t *links, const char *target,
                                     const char *label, size_t label_len) {
    if (!links || links->count >= NAVIGATOR_LINK_MAX || !navigator_link_valid(target)) return 0;
    navigator_link_t *link = &links->entries[links->count];
    memcpy(link->target, target, strlen(target) + 1);
    if (!label || !label_len) {
        label = target;
        label_len = strlen(target);
    }
    size_t n = label_len < sizeof link->label - 1 ? label_len : sizeof link->label - 1;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)label[i];
        link->label[i] = c >= 32 && c < 127 ? (char)c : '?';
    }
    link->label[n] = 0;
    return (int)++links->count;
}

/* A real Gemtext link line, not a substring embedded in arbitrary text. */
static inline int navigator_link_gemtext(navigator_links_t *links, const char *base,
                                         const char *line, size_t len) {
    if (len < 3 || line[0] != '=' || line[1] != '>') return 0;
    size_t start = 2;
    while (start < len && (line[start] == ' ' || line[start] == '\t'))
        ++start;
    size_t end = start;
    while (end < len && line[end] != ' ' && line[end] != '\t')
        ++end;
    size_t label = end;
    while (label < len && (line[label] == ' ' || line[label] == '\t'))
        ++label;
    char target[NAVIGATOR_GEMINI_URI_MAX];
    if (!navigator_link_resolve(base, line + start, end - start, target)) return 0;
    return navigator_link_add(links, target, line + label, len - label);
}

/* Gopher 0/1 menu entry with exactly four fields. Encode selectors as URI
   bytes rather than treating the server-provided selector as a URL. */
static inline int navigator_link_gopher(navigator_links_t *links, const char *line, size_t len) {
    if (len < 5 || (line[0] != '0' && line[0] != '1')) return 0;
    const char *label = line + 1;
    const char *end = line + len;
    const char *tab1 = memchr(label, '\t', (size_t)(end - label));
    if (!tab1) return 0;
    const char *selector = tab1 + 1;
    const char *tab2 = memchr(selector, '\t', (size_t)(end - selector));
    if (!tab2) return 0;
    const char *host = tab2 + 1;
    const char *tab3 = memchr(host, '\t', (size_t)(end - host));
    if (!tab3 || tab3 == host || tab3 - host >= 128 || end - tab3 < 2 || end - tab3 > 6) return 0;
    for (const char *p = host; p < tab3; ++p)
        if (!((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') ||
              *p == '.' || *p == '-'))
            return 0;
    for (const char *p = tab3 + 1; p < end; ++p)
        if (*p < '0' || *p > '9') return 0;
    char target[NAVIGATOR_GEMINI_URI_MAX];
    size_t n = 0;
    memcpy(target, "gopher://", 9);
    n += 9;
    memcpy(target + n, host, (size_t)(tab3 - host));
    n += (size_t)(tab3 - host);
    target[n++] = ':';
    memcpy(target + n, tab3 + 1, (size_t)(end - tab3 - 1));
    n += (size_t)(end - tab3 - 1);
    target[n++] = '/';
    target[n++] = line[0];
    static const char hex[] = "0123456789ABCDEF";
    for (const char *p = selector; p < tab2; ++p) {
        unsigned char c = (unsigned char)*p;
        if (c < 32 || c >= 127) return 0;
        bool safe = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
                    strchr("-._~/", c);
        if (n + (safe ? 1u : 3u) >= sizeof target) return 0;
        if (safe) target[n++] = (char)c;
        else {
            target[n++] = '%';
            target[n++] = hex[c >> 4];
            target[n++] = hex[c & 15];
        }
    }
    target[n] = 0;
    return navigator_link_add(links, target, label, (size_t)(tab1 - label));
}

static inline int navigator_link_plain(navigator_links_t *links, const char *line, size_t len) {
    while (len && (*line == ' ' || *line == '\t')) {
        ++line;
        --len;
    }
    while (len && (line[len - 1] == ' ' || line[len - 1] == '\t'))
        --len;
    char target[NAVIGATOR_GEMINI_URI_MAX];
    if (!len || len >= sizeof target) return 0;
    if (memchr(line, 0, len)) return 0;
    memcpy(target, line, len);
    target[len] = 0;
    return navigator_link_add(links, target, NULL, 0);
}

/* Parse exact numbered selection, never accept a prefix or overflow. */
static inline int navigator_link_number(const char *s) {
    if (!s || !*s) return 0;
    unsigned n = 0;
    while (*s >= '0' && *s <= '9') {
        n = n * 10u + (unsigned)(*s++ - '0');
        if (n > NAVIGATOR_LINK_MAX) return 0;
    }
    return *s ? 0 : (int)n;
}
