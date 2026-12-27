#pragma once
/* HB Link v1 read-only / v2 sync catalogs, flat canonical FAT 8.3 names. */
#include "sha256.h"
#include <string.h>

#define HB_CATALOG_V1_MAX 16
#define HB_CATALOG_V1_FILE_MAX 4096
#define HB_CATALOG_MAX 64
#define HB_CATALOG_FILE_MAX 32768
#define HB_CATALOG_WIRE_CAP 8192

typedef struct {
    char name[13];
    uint32_t size;
    uint8_t digest[SHA256_DIGEST_SIZE];
} hb_catalog_entry_t;

typedef struct {
    hb_catalog_entry_t entries[HB_CATALOG_MAX];
    unsigned count;
    unsigned version;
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
static inline bool hb_catalog_parse_version(const char *data, size_t len, hb_catalog_t *out,
                                            unsigned version) {
    if (version != 1 && version != 2) return false;
    const char *header = version == 1 ? "HBLINK 1\n" : "HBLINK 2\n";
    const size_t header_len = 9;
    unsigned limit = version == 1 ? HB_CATALOG_V1_MAX : HB_CATALOG_MAX;
    uint32_t file_limit = version == 1 ? HB_CATALOG_V1_FILE_MAX : HB_CATALOG_FILE_MAX;
    if (!data || !out || len < header_len || memcmp(data, header, header_len) != 0) return false;
    size_t pos = header_len;
    out->count = 0;
    out->version = version;
    while (pos < len) {
        const char *line = data + pos;
        const char *nl = memchr(line, '\n', len - pos);
        if (!nl) return false;
        size_t n = (size_t)(nl - line);
        pos += n + 1;
        if (n == 3 && !memcmp(line, "END", 3)) return pos == len;
        if (out->count == limit || n < 68 || n > 83) return false;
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
        if (!end || end == p || end - p > 5 || (*p == '0' && end - p > 1) || nl - end != 65)
            return false;
        uint32_t size = 0;
        for (; p < end; ++p) {
            if (*p < '0' || *p > '9') return false;
            size = size * 10 + (uint32_t)(*p - '0');
        }
        if (size > file_limit) return false;
        char hex[SHA256_HEX_SIZE];
        for (size_t i = 0; i < SHA256_HEX_LEN; ++i) {
            char c = end[i + 1];
            if (!((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'))) return false;
            hex[i] = c;
        }
        hex[SHA256_HEX_LEN] = '\0';
        hb_catalog_entry_t *entry = &out->entries[out->count];
        if (!sha256_parse_hex(hex, entry->digest)) return false;
        memcpy(entry->name, name, name_len + 1);
        entry->size = size;
        ++out->count;
    }
    return false;
}

static inline bool hb_catalog_parse(const char *data, size_t len, hb_catalog_t *out) {
    return hb_catalog_parse_version(data, len, out, 1);
}

static inline bool hb_catalog_same(const hb_catalog_entry_t *a, const hb_catalog_entry_t *b) {
    return a->size == b->size && !memcmp(a->digest, b->digest, sizeof a->digest);
}

/* Never replace or remove a file. A sync is the union of missing names,
   with same-name content differences left as conflicts. */
typedef struct {
    unsigned pull, push, conflicts, same;
} hb_sync_plan_t;

static inline hb_sync_plan_t hb_catalog_plan(const hb_catalog_t *local,
                                             const hb_catalog_t *remote) {
    hb_sync_plan_t plan = {0};
    for (unsigned i = 0; i < local->count; ++i) {
        int j = hb_catalog_find(remote, local->entries[i].name);
        if (j < 0) ++plan.push;
        else if (hb_catalog_same(&local->entries[i], &remote->entries[j]))
            ++plan.same;
        else
            ++plan.conflicts;
    }
    for (unsigned i = 0; i < remote->count; ++i)
        if (hb_catalog_find(local, remote->entries[i].name) < 0) ++plan.pull;
    return plan;
}

/* HB Link v2 only accepts a complete HTTP 200 response with a single
   canonical Content-Length and no transfer encoding. The buffer has a
   sentinel at response[received]; binary bytes after the header are valid. */
static inline bool hb_sync_http_body(const char *response, size_t received, size_t *offset,
                                     size_t *length) {
    if (!response || !offset || !length || received < 13 ||
        (memcmp(response, "HTTP/1.0 200 ", 13) != 0 && memcmp(response, "HTTP/1.1 200 ", 13) != 0))
        return false;
    const char *separator = strstr(response, "\r\n\r\n");
    const char *line = strstr(response, "\r\n");
    if (!separator || !line || line > separator || (size_t)(separator - response) > 1024)
        return false;
    line += 2;
    bool found = false;
    size_t declared = 0;
    while (line < separator) {
        const char *end = strstr(line, "\r\n");
        if (!end || end > separator) return false;
        const char *colon = memchr(line, ':', (size_t)(end - line));
        if (!colon || colon == line) return false;
        static const char cl[] = "Content-Length";
        static const char te[] = "Transfer-Encoding";
        size_t keylen = (size_t)(colon - line);
        bool iscl = keylen == sizeof cl - 1;
        bool iste = keylen == sizeof te - 1;
        for (size_t i = 0; (iscl || iste) && i < keylen; ++i) {
            char c = line[i];
            if (c >= 'A' && c <= 'Z') c = (char)(c - 'A' + 'a');
            if (iscl) {
                char k = cl[i];
                if (k >= 'A' && k <= 'Z') k = (char)(k - 'A' + 'a');
                if (c != k) iscl = false;
            }
            if (iste) {
                char k = te[i];
                if (k >= 'A' && k <= 'Z') k = (char)(k - 'A' + 'a');
                if (c != k) iste = false;
            }
        }
        if (iste) return false;
        if (iscl) {
            const char *n = colon + 1;
            if (found || n == end || *n != ' ') return false;
            ++n;
            if (n == end || end - n > 6 || (*n == '0' && end - n > 1)) return false;
            for (; n < end; ++n) {
                if (*n < '0' || *n > '9') return false;
                declared = declared * 10 + (size_t)(*n - '0');
            }
            found = true;
        }
        line = end + 2;
    }
    size_t body = (size_t)(separator - response) + 4;
    if (!found || body > received || declared != received - body) return false;
    *offset = body;
    *length = declared;
    return true;
}
