// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "apps/native_file_apps.h"
#include "core/zip_small.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FILE_LIMIT (1024u * 1024u)
#define TOTAL_LIMIT (4u * 1024u * 1024u)
#define ARCHIVE_LIMIT (TOTAL_LIMIT + 65536u)
#define MEMBERS 64u
#define DEPTH 8u

typedef struct {
    char name[128];
    uint32_t plain, packed, crc, offset;
    bool directory;
    uint16_t method;
} member_t;
typedef struct {
    const mapp_api_t *a;
    const char *path;
    uint8_t *buf;
    uint32_t pos, count, crc, limit;
} sink_t;
typedef struct {
    const mapp_api_t *a;
    int32_t h;
} reader_t;

static unsigned u16(const uint8_t *p) {
    return p[0] | ((unsigned)p[1] << 8);
}
static uint32_t u32(const uint8_t *p) {
    return u16(p) | ((uint32_t)u16(p + 2) << 16);
}
static void w16(uint8_t *p, uint32_t x) {
    p[0] = (uint8_t)x;
    p[1] = (uint8_t)(x >> 8);
}
static void w32(uint8_t *p, uint32_t x) {
    w16(p, x);
    w16(p + 2, x >> 16);
}
void native_file_progress(const mapp_api_t *a, const char *phase, uint32_t done, uint32_t total) {
    if (!a->display_set_cursor || !a->display_print) return;
    char line[41], bar[11];
    unsigned percent = total ? (unsigned)((uint64_t)done * 100u / total) : 100u;
    if (percent > 100) percent = 100;
    for (unsigned i = 0; i < 10; i++)
        bar[i] = i < percent / 10 ? '#' : '-';
    bar[10] = 0;
    snprintf(line, sizeof line, "%-12.12s [%s] %3u%%", phase, bar, percent);
    unsigned n = (unsigned)strlen(line);
    while (n < 40)
        line[n++] = ' ';
    line[n] = 0;
    a->display_set_cursor(0, 16);
    a->display_print(line);
    a->display_set_cursor(0, 17);
}
static bool cancelled(void *ctx) {
    const mapp_api_t *a = ctx;
    a->yield();
    int k = a->keyboard_try_read();
    return k == 'q' || k == 'Q' || k == 27 || k == 3;
}
static bool exact(void *ctx, uint8_t *p, uint32_t n) {
    reader_t *r = ctx;
    while (n) {
        if (cancelled((void *)r->a)) return false;
        int32_t got = r->a->file_read(r->h, p, n);
        if (got <= 0 || (uint32_t)got > n) return false;
        n -= (uint32_t)got;
        p += got;
    }
    return true;
}
static bool at(reader_t *r, uint32_t offset, uint8_t *p, uint32_t n) {
    return native_zip_seek(r->h, offset) && exact(r, p, n);
}
static bool flush(sink_t *s) {
    if (!s->count) return true;
    if (cancelled((void *)s->a) || !native_zip_append(s->path, s->pos, s->buf, s->count))
        return false;
    s->crc = zip_crc_update(s->crc, s->buf, s->count);
    s->pos += s->count;
    s->count = 0;
    return true;
}
static bool emit(void *ctx, const uint8_t *p, uint32_t n) {
    sink_t *s = ctx;
    if (n > s->limit - s->pos - s->count) return false;
    while (n) {
        uint32_t take = ZIP_STREAM_CHUNK - s->count;
        if (take > n) take = n;
        memcpy(s->buf + s->count, p, take);
        s->count += take;
        p += take;
        n -= take;
        if (s->count == ZIP_STREAM_CHUNK && !flush(s)) return false;
    }
    return true;
}
static bool verify(const mapp_api_t *a, const char *path, uint32_t n, uint32_t expected) {
    reader_t r = {a, a->file_open(path, MAPP_FILE_READ)};
    if (r.h < 0) return false;
    uint8_t b[512];
    uint32_t crc = 0xffffffffu, left = n;
    bool ok = native_zip_size(r.h) == (int32_t)n;
    native_file_progress(a, "Readback", 0, n);
    while (ok && left) {
        uint32_t take = left > sizeof b ? sizeof b : left;
        ok = exact(&r, b, take);
        if (ok) {
            crc = zip_crc_update(crc, b, take);
            left -= take;
            if (!left || !((n - left) & 4095u)) native_file_progress(a, "Readback", n - left, n);
        }
    }
    if (a->file_close(r.h)) ok = false;
    return ok && ~crc == expected;
}
static bool absolute(const char *path) {
    if (path[0] != '/') return false;
    if (!path[1]) return true;
    return zip_safe_name((const uint8_t *)path + 1, (uint32_t)strlen(path + 1), false);
}
static bool ask(const mapp_api_t *a, const char *label, char p[128]) {
    p[0] = p[127] = 0;
    int32_t n = a->keyboard_read_line(label, p, 128);
    p[127] = 0;
    return n > 0 && n < 127 && absolute(p);
}
static bool join(char out[256], const char *root, const char *name) {
    int n = snprintf(out, 256, "%s%s%s", root, strcmp(root, "/") ? "/" : "", name);
    return n > 0 && n < 256;
}
static bool confirm(const mapp_api_t *a) {
    int k = a->keyboard_read();
    return k == 'y' || k == 'Y';
}
static bool equals(const char *a, const char *b) {
    for (;; a++, b++) {
        unsigned x = (unsigned char)*a, y = (unsigned char)*b;
        if (x >= 'a' && x <= 'z') x -= 32;
        if (y >= 'a' && y <= 'z') y -= 32;
        if (x != y) return false;
        if (!x) return true;
    }
}
typedef struct {
    member_t *m;
    unsigned count;
    uint32_t total;
} manifest_t;
static bool add(manifest_t *m, const char *name, uint32_t size, bool dir) {
    size_t n = strlen(name);
    if (m->count == MEMBERS || size > FILE_LIMIT || size > TOTAL_LIMIT - m->total ||
        !zip_safe_name((const uint8_t *)name, (uint32_t)n, false) || (dir && n >= 127))
        return false;
    for (unsigned i = 0; i < m->count; i++)
        if (equals(name, m->m[i].name)) return false;
    member_t *e = &m->m[m->count++];
    memset(e, 0, sizeof *e);
    strcpy(e->name, name);
    e->directory = dir;
    e->plain = size;
    m->total += size;
    return true;
}
typedef struct {
    unsigned target, seen;
    bool found, dir, bad;
    uint32_t size;
    char name[128];
} list_t;
static void entry(const char *shortname, const char *longname, uint32_t size, uint32_t dir,
                  void *ctx) {
    list_t *s = ctx;
    const char *n = longname && *longname ? longname : shortname;
    if (!n || !strcmp(n, ".") || !strcmp(n, "..")) return;
    if (s->seen++ != s->target) return;
    s->found = true;
    s->dir = dir != 0;
    s->size = dir ? 0 : size;
    size_t len = strlen(n);
    if (!zip_safe_name((const uint8_t *)n, (uint32_t)len, true)) s->bad = true;
    else
        strcpy(s->name, n);
}
static bool scan(const mapp_api_t *a, const char *root, const char *relative, manifest_t *m,
                 unsigned depth) {
    if (depth >= DEPTH) return false;
    char src[256], child[128];
    if (*relative) {
        if (!join(src, root, relative)) return false;
    } else
        strcpy(src, root);
    for (unsigned i = 0;; i++) {
        if (cancelled((void *)a)) return false;
        list_t s = {.target = i};
        if (a->file_list(src, entry, &s)) return false;
        if (!s.found) return true;
        if (s.bad) return false;
        int n = snprintf(child, sizeof child, "%s%s%s", relative, *relative ? "/" : "", s.name);
        if (n < 1 || n >= (int)sizeof child || !add(m, child, s.size, s.dir)) return false;
        if (s.dir && !scan(a, root, child, m, depth + 1)) return false;
    }
}
// Two deterministic passes: first measure CRC/packed length, then write a
// classic header with known sizes and recompress. No data descriptors needed.
static bool payload(const mapp_api_t *a, const char *src, member_t *e, uint8_t *data,
                    uint8_t *packed, sink_t *out, bool measure) {
    if (e->directory) return true;
    reader_t r = {a, a->file_open(src, MAPP_FILE_READ)};
    if (r.h < 0) return false;
    bool ok = native_zip_size(r.h) == (int32_t)e->plain;
    uint32_t left = e->plain, npacked = 0, crc = 0xffffffffu;
    native_file_progress(a, measure ? "Measuring" : "Compressing", 0, e->plain);
    while (ok && left) {
        uint32_t n = left > ZIP_STREAM_CHUNK ? ZIP_STREAM_CHUNK : left, got = n;
        ok = exact(&r, data, n);
        if (!ok) break;
        crc = zip_crc_update(crc, data, n);
        left -= n;
        if (measure || e->method == 8) {
            ok = zip_deflate_chunk(data, n, packed, ZIP_STREAM_CHUNK + 5, &got, !left, cancelled,
                                   (void *)a) == ZIP_SMALL_OK;
            if (ok && out) ok = emit(out, packed, got);
        } else if (out)
            ok = emit(out, data, n);
        npacked += got;
        native_file_progress(a, measure ? "Measuring" : "Compressing", e->plain - left, e->plain);
    }
    if (a->file_close(r.h)) ok = false;
    if (!ok) return false;
    if (measure) {
        e->crc = ~crc;
        e->method = npacked < e->plain ? 8 : 0;
        e->packed = e->method ? npacked : e->plain;
        return true;
    }
    return e->crc == ~crc && e->packed == npacked;
}
static bool header(sink_t *s, const member_t *e, bool central) {
    uint8_t h[46] = {0};
    unsigned n = (unsigned)strlen(e->name) + (e->directory ? 1 : 0);
    w32(h, central ? 0x02014b50u : 0x04034b50u);
    w16(h + 4, 20);
    unsigned base = central ? 2 : 0;
    if (central) w16(h + 6, 20);
    w16(h + 8 + base, e->method);
    w16(h + 12 + base, 0x21);
    w32(h + 14 + base, e->crc);
    w32(h + 18 + base, e->packed);
    w32(h + 22 + base, e->plain);
    w16(h + 26 + base, n);
    if (central) {
        if (e->directory) w32(h + 38, 0x10);
        w32(h + 42, e->offset);
    }
    return emit(s, h, central ? 46 : 30) &&
           emit(s, (const uint8_t *)e->name, n - (e->directory ? 1 : 0)) &&
           (!e->directory || emit(s, (const uint8_t *)"/", 1));
}
static void pack_manifest(const mapp_api_t *a, const char *root, const char *dst, manifest_t m,
                          bool tree) {
    char src[256];
    uint8_t *work = malloc(3 * ZIP_STREAM_CHUNK + 5);
    if (!work) {
        a->display_print("Not enough RAM.\n");
        goto done;
    }
    if (!m.count) {
        a->display_print("Empty, invalid, cancelled or over limits.\n");
        goto done;
    }
    char msg[80];
    snprintf(msg, sizeof msg, "%u entries. Y create new ZIP (1 MiB/file).\n", m.count);
    a->display_print(msg);
    if (!confirm(a)) goto done;
    // Measure all files before any output is opened.
    for (unsigned i = 0; i < m.count; i++) {
        member_t *e = &m.m[i];
        if (tree) {
            if (!join(src, root, e->name)) goto done;
        } else
            strcpy(src, root);
        if (!payload(a, src, e, work, work + ZIP_STREAM_CHUNK, NULL, true)) {
            a->display_print("Source read failed or cancelled.\n");
            goto done;
        }
    }
    static const uint8_t empty = 0;
    int32_t made = native_create_verified(dst, &empty, 0);
    if (made) {
        a->display_print(made == -3 ? "Destination exists; unchanged.\n" : "Cannot create ZIP.\n");
        goto done;
    }
    sink_t sink = {a, dst, work + 2 * ZIP_STREAM_CHUNK + 5, 0, 0, 0xffffffffu, ARCHIVE_LIMIT};
    for (unsigned i = 0; i < m.count; i++) {
        member_t *e = &m.m[i];
        e->offset = sink.pos + sink.count;
        if (tree) {
            if (!join(src, root, e->name)) goto failed;
        } else
            strcpy(src, root);
        if (!header(&sink, e, false) ||
            !payload(a, src, e, work, work + ZIP_STREAM_CHUNK, &sink, false))
            goto failed;
    }
    uint32_t cd = sink.pos + sink.count;
    for (unsigned i = 0; i < m.count; i++)
        if (!header(&sink, &m.m[i], true)) goto failed;
    uint8_t end[22] = {0};
    w32(end, 0x06054b50u);
    w16(end + 8, m.count);
    w16(end + 10, m.count);
    w32(end + 12, sink.pos + sink.count - cd);
    w32(end + 16, cd);
    if (!emit(&sink, end, 22) || !flush(&sink) || !verify(a, dst, sink.pos, ~sink.crc)) goto failed;
    a->display_print("Streaming ZIP created; CRC readback verified.\n");
    goto done;
failed:
    a->display_print("Stopped; inspect partial new ZIP. Sources unchanged.\n");
done:
    free(work);
    free(m.m);
}

void native_zip_stream_pack(const mapp_api_t *a, bool tree) {
    char root[128], dst[128];
    if (!ask(a, tree ? "Source directory: " : "Source file: ", root) ||
        !ask(a, "New /archive.zip: ", dst) || !dst[1])
        return;
    manifest_t m = {.m = calloc(MEMBERS, sizeof(member_t))};
    if (!m.m) {
        a->display_print("Not enough RAM.\n");
        return;
    }
    bool ok;
    if (tree) ok = a->file_list && scan(a, root, "", &m, 0);
    else {
        int32_t h = a->file_open(root, MAPP_FILE_READ);
        int32_t n = h < 0 ? -1 : native_zip_size(h);
        if (h >= 0) a->file_close(h);
        const char *base = strrchr(root, '/');
        ok = n >= 0 && base && add(&m, base + 1, (uint32_t)n, false);
    }
    if (!ok) {
        free(m.m);
        a->display_print("Empty, invalid, cancelled or over limits.\n");
        return;
    }
    pack_manifest(a, root, dst, m, tree);
}
void native_zip_pack_selection(const mapp_api_t *a, const char *root, const char *dst,
                               const native_zip_source_t *items, unsigned count) {
    manifest_t m = {.m = calloc(MEMBERS, sizeof(member_t))};
    if (!m.m) {
        a->display_print("Not enough RAM.\n");
        return;
    }
    bool ok = count > 0 && count <= 32;
    for (unsigned i = 0; ok && i < count; i++) {
        const native_zip_source_t *e = &items[i];
        ok = zip_safe_name((const uint8_t *)e->name, (uint32_t)strlen(e->name), true) &&
             add(&m, e->name, e->directory ? 0 : e->size, e->directory);
        if (ok && e->directory) ok = scan(a, root, e->name, &m, 1);
    }
    if (!ok) {
        free(m.m);
        a->display_print("Invalid, cancelled or over limits.\n");
        return;
    }
    pack_manifest(a, root, dst, m, true);
}

typedef struct {
    uint32_t cd, end, count;
} catalog_t;
static bool catalog(reader_t *r, catalog_t *cat) {
    int32_t size = native_zip_size(r->h);
    uint8_t e[22];
    if (size < 22 || (uint32_t)size > ARCHIVE_LIMIT || !at(r, (uint32_t)size - 22, e, 22) ||
        u32(e) != 0x06054b50u || u16(e + 4) || u16(e + 6) || u16(e + 20) ||
        u16(e + 8) != u16(e + 10))
        return false;
    cat->end = (uint32_t)size - 22;
    cat->cd = u32(e + 16);
    cat->count = u16(e + 10);
    return cat->count && cat->count <= MEMBERS && cat->cd <= cat->end &&
           u32(e + 12) == cat->end - cat->cd && cat->count * 46u <= cat->end - cat->cd;
}
static bool metadata(reader_t *r, const catalog_t *cat, uint32_t *next, member_t *e) {
    uint8_t c[46], h[30], localname[128];
    uint32_t p = *next;
    if (p > cat->end || cat->end - p < 46 || !at(r, p, c, 46) || u32(c) != 0x02014b50u ||
        u16(c + 34))
        return false;
    unsigned nl = u16(c + 28), extra = u16(c + 30), comment = u16(c + 32), flags = u16(c + 8);
    if (!nl || nl > 127 || nl + extra + comment > cat->end - p - 46) return false;
    *next = p + 46 + nl + extra + comment;
    if (!exact(r, (uint8_t *)e->name, nl)) return false;
    e->name[nl] = 0;
    e->directory = e->name[nl - 1] == '/';
    unsigned len = nl - (e->directory ? 1 : 0);
    e->method = (uint16_t)u16(c + 10);
    e->crc = u32(c + 16);
    e->packed = u32(c + 20);
    e->plain = u32(c + 24);
    uint32_t loc = u32(c + 42), attrs = u32(c + 38), mode = (attrs >> 16) & 0170000u;
    if ((flags & ~0x0806u) || (e->method != 0 && e->method != 8) || e->plain > FILE_LIMIT ||
        (!e->directory && (attrs & 0x10u)) || (e->directory && e->plain) ||
        (c[5] == 3 && mode && mode != (e->directory ? 0040000u : 0100000u)) ||
        !zip_safe_name((const uint8_t *)e->name, len, false))
        return false;
    if (loc > cat->cd || cat->cd - loc < 30 || !at(r, loc, h, 30) || u32(h) != 0x04034b50u ||
        u16(h + 6) != flags || u16(h + 8) != e->method || u32(h + 14) != e->crc ||
        u32(h + 18) != e->packed || u32(h + 22) != e->plain || u16(h + 26) != nl)
        return false;
    uint32_t head = 30u + nl + u16(h + 28);
    if (head > cat->cd - loc || e->packed > cat->cd - loc - head || !exact(r, localname, nl) ||
        memcmp(localname, e->name, nl))
        return false;
    e->name[len] = 0;
    e->offset = loc + head;
    return e->method || e->packed == e->plain;
}
typedef struct {
    const mapp_api_t *a;
    sink_t *sink;
    uint32_t done, total;
    const char *phase;
} progress_output_t;
static bool decoded_progress(void *ctx, const uint8_t *p, uint32_t n) {
    progress_output_t *pr = ctx;
    if (pr->sink && !emit(pr->sink, p, n)) return false;
    pr->done += n;
    if (pr->done == pr->total || !(pr->done & 4095u))
        native_file_progress(pr->a, pr->phase, pr->done, pr->total);
    return true;
}
static bool decode(reader_t *r, const member_t *e, uint8_t *window, sink_t *sink) {
    if (!native_zip_seek(r->h, e->offset)) return false;
    progress_output_t pr = {r->a, sink, 0, e->plain, sink ? "Inflating" : "Checking CRC"};
    native_file_progress(r->a, pr.phase, 0, pr.total);
    if (e->method == 8)
        return zip_inflate_stream(exact, r, e->packed, decoded_progress, &pr, e->plain, e->crc,
                                  window, cancelled, (void *)r->a) == ZIP_SMALL_OK;
    uint32_t crc = 0xffffffffu, left = e->plain;
    while (left) {
        uint32_t n = left > ZIP_STREAM_CHUNK ? ZIP_STREAM_CHUNK : left;
        if (!exact(r, window, n) || !decoded_progress(&pr, window, n)) return false;
        crc = zip_crc_update(crc, window, n);
        left -= n;
    }
    return ~crc == e->crc;
}
static bool parents(char *path, unsigned start) {
    for (unsigned i = start; path[i]; i++)
        if (path[i] == '/') {
            path[i] = 0;
            int r = native_ensure_directory(path);
            path[i] = '/';
            if (r) return false;
        }
    return true;
}
static void extract_members(const mapp_api_t *a, const char *src, const char *root,
                            uint64_t selection, unsigned expected_count) {
    char path[256];
    catalog_t cat;
    if (!a->file_mkdir) return;
    uint8_t *window = malloc(32768u + ZIP_STREAM_CHUNK);
    if (!window) {
        a->display_print("Not enough RAM for streaming inflate.\n");
        return;
    }
    reader_t r = {a, a->file_open(src, MAPP_FILE_READ)};
    bool created = false;
    if (r.h < 0 || !catalog(&r, &cat) || (expected_count && cat.count != expected_count)) goto fail;
    for (unsigned pass = 0; pass < 2; pass++) {
        uint32_t next = cat.cd, total = 0;
        for (unsigned i = 0; i < cat.count; i++) {
            member_t e;
            if (!metadata(&r, &cat, &next, &e) || e.plain > TOTAL_LIMIT - total ||
                !join(path, root, e.name))
                goto fail;
            total += e.plain;
            if (!(selection & (UINT64_C(1) << i))) continue;
            native_file_progress(a, pass ? "Extracting" : "Checking ZIP", i, cat.count);
            if (!pass) {
                if (!decode(&r, &e, window, NULL)) goto fail;
                continue;
            }
            if (!parents(path, (unsigned)strlen(root) + 1)) goto fail;
            if (e.directory) {
                if (!decode(&r, &e, window, NULL) || native_ensure_directory(path)) goto fail;
                continue;
            }
            static const uint8_t empty = 0;
            if (native_create_verified(path, &empty, 0)) goto fail;
            sink_t sink = {a, path, window + 32768u, 0, 0, 0xffffffffu, FILE_LIMIT};
            if (!decode(&r, &e, window, &sink) || !flush(&sink) || sink.pos != e.plain ||
                ~sink.crc != e.crc)
                goto fail;
            // Close archive before readback so only one open handle is needed.
            if (a->file_close(r.h)) {
                r.h = -1;
                goto fail;
            }
            r.h = -1;
            if (!verify(a, path, e.plain, e.crc)) goto fail;
            r.h = a->file_open(src, MAPP_FILE_READ);
            if (r.h < 0) goto fail;
        }
        if (next != cat.end) goto fail;
        if (!pass) {
            a->display_print("All selected members verified. Y extract to new dir.\n");
            if (!confirm(a)) goto done;
            if (a->file_mkdir(root)) {
                a->display_print("Cannot create new directory.\n");
                goto done;
            }
            created = true;
        }
    }
    native_file_progress(a, "Extracting", cat.count, cat.count);
    a->display_print("Streaming ZIP extracted; CRC readback verified.\n");
    goto done;
fail:
    a->display_print(created ? "Stopped; inspect partial new directory.\n"
                             : "Invalid, unsupported, cancelled or over limits.\n");
done:
    if (r.h >= 0) a->file_close(r.h);
    free(window);
}

void native_zip_stream_extract(const mapp_api_t *a) {
    char src[128], root[128];
    if (!ask(a, "ZIP input: ", src) || !ask(a, "New /output directory: ", root) || !root[1]) return;
    extract_members(a, src, root, UINT64_MAX, 0);
}

static bool load_browser(const mapp_api_t *a, const char *archive, member_t *items,
                         unsigned *count) {
    reader_t r = {a, a->file_open(archive, MAPP_FILE_READ)};
    if (r.h < 0) return false;
    catalog_t cat;
    bool ok = catalog(&r, &cat);
    uint32_t next = ok ? cat.cd : 0, total = 0;
    for (unsigned i = 0; ok && i < cat.count; i++) {
        ok = metadata(&r, &cat, &next, &items[i]) && items[i].plain <= TOTAL_LIMIT - total;
        if (ok) total += items[i].plain;
    }
    if (ok) ok = next == cat.end;
    if (a->file_close(r.h)) ok = false;
    if (ok) *count = cat.count;
    return ok;
}
void native_zip_browser(const mapp_api_t *a, const char *archive, const char *destination_dir) {
    unsigned selected = 0, top = 0, count = 0;
    uint64_t marked = 0;
    member_t *items = NULL;
    for (;;) {
        if (!items) {
            items = calloc(MEMBERS, sizeof(member_t));
            if (!items) {
                a->display_print("Not enough RAM.\n");
                (void)a->keyboard_read();
                return;
            }
            if (!load_browser(a, archive, items, &count)) {
                free(items);
                a->display_print("Unsupported or invalid ZIP. Any key: back.\n");
                (void)a->keyboard_read();
                return;
            }
        }
        if (selected >= count) selected = 0;
        if (top > selected) top = selected;
        if (selected >= top + 12) top = selected - 11;
        a->display_clear();
        a->display_print("ZIP browser - headers only\nJ/K Space mark X extract A all Q back\n");
        for (unsigned i = top; i < count && i < top + 12; i++) {
            char line[41];
            snprintf(line, sizeof line, "%c%c%c %-34.34s", i == selected ? '>' : ' ',
                     marked & (UINT64_C(1) << i) ? '*' : ' ', items[i].directory ? '/' : ' ',
                     items[i].name);
            a->display_set_cursor(0, (int32_t)(i - top + 2));
            a->display_print(line);
        }
        member_t *e = &items[selected];
        a->display_set_cursor(0, 14);
        char detail[41];
        snprintf(detail, sizeof detail, "%u/%u  %lu bytes  %s", selected + 1, count,
                 (unsigned long)e->plain,
                 e->directory ? "dir"
                 : e->method  ? "deflate"
                              : "store");
        a->display_print(detail);
        a->display_set_cursor(0, 15);
        a->display_print(e->name);
        a->display_set_cursor(0, 19);
        a->display_print("Enter mark tree; U clear");
        int k = a->keyboard_read();
        if (k == 'q' || k == 'Q' || k == 27 || k == 3) {
            free(items);
            return;
        }
        if (k == 'j' || k == 'J' || k == 0xb4) {
            if (selected + 1 < count) selected++;
            continue;
        }
        if (k == 'k' || k == 'K' || k == 0xb5) {
            if (selected) selected--;
            continue;
        }
        if (k == ' ') {
            marked ^= UINT64_C(1) << selected;
            continue;
        }
        if (k == 13 || k == 10) {
            uint64_t mask = UINT64_C(1) << selected;
            if (items[selected].directory) {
                size_t len = strlen(items[selected].name);
                for (unsigned i = 0; i < count; i++) {
                    if (!strncmp(items[i].name, items[selected].name, len) &&
                        items[i].name[len] == '/')
                        mask |= UINT64_C(1) << i;
                }
            }
            if ((marked & mask) == mask) marked &= ~mask;
            else
                marked |= mask;
            continue;
        }
        if (k == 'u' || k == 'U') {
            marked = 0;
            continue;
        }
        if (k != 'x' && k != 'X' && k != 'a' && k != 'A') continue;
        uint64_t mask = (k == 'a' || k == 'A') ? UINT64_MAX
                        : marked               ? marked
                                               : UINT64_C(1) << selected;
        char name[128], root[256];
        a->display_clear();
        a->display_print("New extraction folder in:\n");
        a->display_print(destination_dir);
        a->display_print("\n");
        name[0] = name[127] = 0;
        int32_t n = a->keyboard_read_line("Folder name: ", name, sizeof name);
        name[127] = 0;
        if (n <= 0 || n >= 127 || !zip_safe_name((const uint8_t *)name, (uint32_t)n, true) ||
            !join(root, destination_dir, name))
            continue;
        free(items);
        items = NULL;
        extract_members(a, archive, root, mask, count);
        a->display_print("Any key: back to archive\n");
        (void)a->keyboard_read();
        marked = 0;
    }
}
