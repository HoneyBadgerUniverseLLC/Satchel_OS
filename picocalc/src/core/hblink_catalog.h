#pragma once
/* HB Link catalog v1: metadata only, flat canonical FAT 8.3 names. */
#include "sha256.h"
#include <string.h>

#define HB_CATALOG_MAX 16
#define HB_CATALOG_FILE_MAX 4096

typedef struct {
    char name[13];
    uint32_t size;
    uint8_t digest[SHA256_DIGEST_SIZE];
} hb_catalog_entry_t;

typedef struct {
    hb_catalog_entry_t entries[HB_CATALOG_MAX];
    unsigned count;
} hb_catalog_t;

/* ASCII-only policy shared with the host. Normalize case, never aliases. */
static inline bool hb_catalog_name(const char *s, char out[13]) {
    unsigned stem = 0, ext = 0, n = 0;
    bool dot = false;
    if (!s || !*s) return false;
    for (; *s; ++s) {
        char c = *s;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        bool alnum = (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
        if (!n && !alnum) return false;
        if (n == 12) return false;
        if (c == '.' && !dot) {
            dot = true;
        } else {
            if (!alnum && c != '_' && c != '-') return false;
            if (dot) {
                if (++ext > 3) return false;
            } else if (++stem > 8) {
                return false;
            }
        }
        out[n++] = c;
    }
    out[n] = '\0';
    return stem && (!dot || ext);
}

static inline int hb_catalog_find(const hb_catalog_t *catalog, const char *name) {
    for (unsigned i = 0; i < catalog->count; ++i)
        if (!strcmp(catalog->entries[i].name, name)) return (int)i;
    return -1;
}

/* No mutation of input; refuse wrong versions, duplicate names, premature EOF,
   noncanonical sizes and extra data. Caller discards output on failure. */
static inline bool hb_catalog_parse(const char *data, size_t len, hb_catalog_t *out) {
    static const char header[] = "HBLINK 1\n";
    if (!data || !out || len < sizeof header - 1 || memcmp(data, header, sizeof header - 1) != 0)
        return false;
    size_t pos = sizeof header - 1;
    out->count = 0;
    while (pos < len) {
        const char *line = data + pos;
        const char *nl = memchr(line, '\n', len - pos);
        if (!nl) return false;
        size_t n = (size_t)(nl - line);
        pos += n + 1;
        if (n == 3 && !memcmp(line, "END", 3)) return pos == len;
        if (out->count == HB_CATALOG_MAX || n < 68 || n > 82) return false;
        const char *space = memchr(line, ' ', n);
        if (!space || space == line || space - line > 12) return false;
        char raw[13], name[13];
        size_t name_len = (size_t)(space - line);
        for (size_t i = 0; i < name_len; ++i) {
            if (!line[i]) return false;
            raw[i] = line[i];
        }
        raw[name_len] = '\0';
        if (!hb_catalog_name(raw, name) || strcmp(raw, name) != 0 ||
            hb_catalog_find(out, name) >= 0)
            return false;
        const char *p = space + 1;
        const char *end = memchr(p, ' ', (size_t)(nl - p));
        if (!end || end == p || end - p > 4 || (*p == '0' && end - p > 1) || nl - end != 65)
            return false;
        uint32_t size = 0;
        for (; p < end; ++p) {
            if (*p < '0' || *p > '9') return false;
            size = size * 10 + (uint32_t)(*p - '0');
        }
        if (size > HB_CATALOG_FILE_MAX) return false;
        char hex[SHA256_HEX_SIZE];
        for (size_t i = 0; i < SHA256_HEX_LEN; ++i) {
            char c = end[i + 1];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
            hex[i] = c;
        }
        hex[SHA256_HEX_LEN] = '\0';
        hb_catalog_entry_t *entry = &out->entries[out->count];
        if (!sha256_parse_hex(hex, entry->digest)) return false;
        strcpy(entry->name, name);
        entry->size = size;
        ++out->count;
    }
    return false;
}

static inline bool hb_catalog_same(const hb_catalog_entry_t *a, const hb_catalog_entry_t *b) {
    return a->size == b->size && !memcmp(a->digest, b->digest, sizeof a->digest);
}
