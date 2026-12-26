// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "zip_small.h"
#include <stddef.h>
#include <string.h>

static uint16_t u16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t u32(const uint8_t *p) {
    return (uint32_t)u16(p) | ((uint32_t)u16(p + 2) << 16);
}
static void w16(uint8_t *p, uint32_t v) {
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}
static void w32(uint8_t *p, uint32_t v) {
    w16(p, v);
    w16(p + 2, v >> 16);
}
static bool stop(zip_cancel_fn cancel, void *ctx) {
    return cancel && cancel(ctx);
}
/* A physical keyboard transaction takes milliseconds. Poll by bytes consumed
 * or produced rather than each literal/match, while keeping bounded work
 * between checks. A single DEFLATE match advances at most 258 bytes. */
#define ZIP_CANCEL_STEP 256u
static bool checkpoint(zip_cancel_fn cancel, void *ctx, uint32_t at, uint32_t *next) {
    if (at < *next) return false;
    *next = at + ZIP_CANCEL_STEP;
    return stop(cancel, ctx);
}
uint32_t zip_crc_update(uint32_t crc, const uint8_t *p, uint32_t n) {
    while (n--) {
        crc ^= *p++;
        for (unsigned i = 0; i < 8; i++)
            crc = (crc >> 1) ^ ((crc & 1u) ? 0xedb88320u : 0u);
    }
    return crc;
}
static uint32_t crc32(const uint8_t *p, uint32_t n) {
    return ~zip_crc_update(0xffffffffu, p, n);
}
bool zip_safe_name(const uint8_t *p, uint32_t n, bool flat) {
    if (!n || n > 127 || p[0] == '/' || p[n - 1] == '/') return false;
    uint32_t start = 0;
    for (uint32_t i = 0; i <= n; i++) {
        if (i == n || p[i] == '/') {
            uint32_t len = i - start;
            if ((flat && i != n) || !len || (len == 1 && p[start] == '.') ||
                (len == 2 && p[start] == '.' && p[start + 1] == '.') || p[i - 1] == '.' ||
                p[i - 1] == ' ')
                return false;
            start = i + 1;
        } else if (p[i] < 32 || p[i] > 126 || p[i] == '\\' || p[i] == ':' || p[i] == '<' ||
                   p[i] == '>' || p[i] == '|' || p[i] == '"' || p[i] == '*' || p[i] == '?')
            return false;
    }
    return true;
}
static const uint16_t lengths[29] = {3,  4,  5,  6,   7,   8,   9,   10,  11, 13,
                                     15, 17, 19, 23,  27,  31,  35,  43,  51, 59,
                                     67, 83, 99, 115, 131, 163, 195, 227, 258};
static const uint8_t lx[29] = {0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2,
                               2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0};
static const uint16_t distances[30] = {
    1,   2,   3,   4,   5,   7,    9,    13,   17,   25,   33,   49,   65,    97,    129,
    193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577};
static const uint8_t dx[30] = {0, 0, 0, 0, 1, 1, 2, 2,  3,  3,  4,  4,  5,  5,  6,
                               6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13};
typedef struct {
    uint8_t *p;
    uint32_t cap, pos, bits;
    unsigned have;
    bool fail;
} bitout_t;
static void put(bitout_t *b, uint32_t v, unsigned n) {
    if (b->fail) return;
    b->bits |= v << b->have;
    b->have += n;
    while (b->have >= 8) {
        if (b->pos == b->cap) {
            b->fail = true;
            return;
        }
        b->p[b->pos++] = (uint8_t)b->bits;
        b->bits >>= 8;
        b->have -= 8;
    }
}
static unsigned rev(unsigned v, unsigned n) {
    unsigned r = 0;
    while (n--) {
        r = (r << 1) | (v & 1u);
        v >>= 1;
    }
    return r;
}
static void fixed(bitout_t *b, unsigned sym) {
    if (sym < 144) put(b, rev(0x30u + sym, 8), 8);
    else if (sym < 256)
        put(b, rev(0x190u + sym - 144, 9), 9);
    else if (sym < 280)
        put(b, rev(sym - 256, 7), 7);
    else
        put(b, rev(0xc0u + sym - 280, 8), 8);
}
static zip_small_result_t deflate_fixed(const uint8_t *p, uint32_t n, uint8_t *out, uint32_t cap,
                                        uint32_t *used, bool final, zip_cancel_fn cancel,
                                        void *ctx) {
    bitout_t b = {.p = out, .cap = cap};
    put(&b, final ? 3 : 2, 3); // fixed-Huffman block
    uint32_t next_poll = 0;
    for (uint32_t i = 0; i < n && !b.fail;) {
        if (checkpoint(cancel, ctx, i, &next_poll)) return ZIP_SMALL_CANCELLED;
        unsigned best = 0, dist = 0, maxdist = i < 256 ? i : 256,
                 maxlen = n - i < 258 ? n - i : 258;
        for (unsigned d = 1; maxlen >= 3 && d <= maxdist && best < maxlen; d++) {
            // A match shorter than three bytes is not representable.
            if (p[i] != p[i - d] || p[i + 1] != p[i + 1 - d] ||
                p[i + 2] != p[i + 2 - d])
                continue;
            unsigned l = 3;
            while (l < maxlen && p[i + l] == p[i + l - d])
                l++;
            if (l > best && l >= 3) {
                best = l;
                dist = d;
            }
        }
        if (best < 3) {
            fixed(&b, p[i++]);
            continue;
        }
        unsigned l = 28, d = 29;
        while (lengths[l] > best)
            l--;
        while (distances[d] > dist)
            d--;
        fixed(&b, 257u + l);
        if (lx[l]) put(&b, best - lengths[l], lx[l]);
        put(&b, rev(d, 5), 5);
        if (dx[d]) put(&b, dist - distances[d], dx[d]);
        i += best;
    }
    if (!b.fail) fixed(&b, 256);
    // A non-final fixed block needs a valid byte-alignment marker, not
    // raw padding. Add an empty non-final stored block (RFC 1951).
    if (!final && !b.fail) {
        put(&b, 0, 3);
        if (b.have) put(&b, 0, 8 - b.have);
        put(&b, 0, 16);
        put(&b, 65535u, 16);
    }
    if (!b.fail && b.have) put(&b, 0, 8 - b.have);
    if (b.fail) return ZIP_SMALL_LIMIT;
    *used = b.pos;
    return ZIP_SMALL_OK;
}
zip_small_result_t zip_deflate_chunk(const uint8_t *p, uint32_t n, uint8_t *out, uint32_t cap,
                                     uint32_t *used, bool final, zip_cancel_fn cancel, void *ctx) {
    if (!p || !out || !used || n > ZIP_STREAM_CHUNK || cap < n + 5u) return ZIP_SMALL_LIMIT;
    zip_small_result_t r = deflate_fixed(p, n, out, cap, used, final, cancel, ctx);
    if (r == ZIP_SMALL_CANCELLED) return r;
    if (r == ZIP_SMALL_OK && *used < n + 5u) return r;
    // Incompressible blocks are stored inside the same DEFLATE stream.
    out[0] = final ? 1 : 0;
    w16(out + 1, n);
    w16(out + 3, ~n);
    memcpy(out + 5, p, n);
    *used = n + 5;
    return ZIP_SMALL_OK;
}
typedef struct {
    const uint8_t *p;
    uint32_t n, pos, bits;
    unsigned have;
    bool fail;
    zip_read_fn read;
    void *ctx;
    uint8_t *buf;
    uint32_t have_bytes, next_byte;
} bitin_t;
static unsigned get(bitin_t *b, unsigned n) {
    while (b->have < n) {
        if (b->pos == b->n) {
            b->fail = true;
            return 0;
        }
        uint8_t byte;
        if (b->read) {
            if (b->next_byte == b->have_bytes) {
                uint32_t take = b->n - b->pos;
                if (take > 512) take = 512;
                if (!b->read(b->ctx, b->buf, take)) {
                    b->fail = true;
                    return 0;
                }
                b->next_byte = 0;
                b->have_bytes = take;
            }
            byte = b->buf[b->next_byte++];
        } else
            byte = b->p[b->pos];
        b->pos++;
        b->bits |= (uint32_t)byte << b->have;
        b->have += 8;
    }
    unsigned v = b->bits & ((1u << n) - 1u);
    b->bits >>= n;
    b->have -= n;
    return v;
}
typedef struct {
    uint16_t count[16], symbol[288];
} huff_t;
static bool tree(huff_t *t, const uint8_t *lens, unsigned n) {
    uint16_t next[16] = {0};
    memset(t->count, 0, sizeof t->count);
    for (unsigned i = 0; i < n; i++) {
        if (lens[i] > 15) return false;
        t->count[lens[i]]++;
    }
    t->count[0] = 0;
    int left = 1;
    for (unsigned i = 1; i <= 15; i++) {
        left = (left << 1) - t->count[i];
        if (left < 0) return false;
        if (i < 15) next[i + 1] = (uint16_t)(next[i] + t->count[i]);
    }
    for (unsigned i = 0; i < n; i++)
        if (lens[i]) t->symbol[next[lens[i]]++] = (uint16_t)i;
    return true;
}
static int symbol(bitin_t *b, const huff_t *t) {
    unsigned code = 0, first = 0, index = 0;
    for (unsigned len = 1; len <= 15; len++) {
        code = (code << 1) | get(b, 1);
        if (b->fail) return -1;
        unsigned count = t->count[len];
        if (code >= first && code - first < count) return t->symbol[index + code - first];
        index += count;
        first = (first + count) << 1;
    }
    return -1;
}
static bool huffman(bitin_t *b, unsigned type, huff_t *lit, huff_t *dist) {
    uint8_t lens[320];
    if (type == 1) {
        for (unsigned i = 0; i < 288; i++)
            lens[i] = (i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8);
        for (unsigned i = 288; i < 320; i++)
            lens[i] = 5;
        return tree(lit, lens, 288) && tree(dist, lens + 288, 32);
    }
    unsigned nl = get(b, 5) + 257, nd = get(b, 5) + 1, nc = get(b, 4) + 4;
    if (b->fail || nl > 286 || nd > 32) return false;
    static const uint8_t order[19] = {16, 17, 18, 0, 8,  7, 9,  6, 10, 5,
                                      11, 4,  12, 3, 13, 2, 14, 1, 15};
    uint8_t cl[19] = {0};
    for (unsigned i = 0; i < nc; i++)
        cl[order[i]] = (uint8_t)get(b, 3);
    huff_t ct;
    if (b->fail || !tree(&ct, cl, 19)) return false;
    unsigned at = 0;
    while (at < nl + nd) {
        int s = symbol(b, &ct);
        if (s < 0) return false;
        if (s < 16) lens[at++] = (uint8_t)s;
        else {
            unsigned run;
            uint8_t val = 0;
            if (s == 16) {
                if (!at) return false;
                val = lens[at - 1];
                run = get(b, 2) + 3;
            } else if (s == 17)
                run = get(b, 3) + 3;
            else if (s == 18)
                run = get(b, 7) + 11;
            else
                return false;
            if (b->fail || run > nl + nd - at) return false;
            while (run--)
                lens[at++] = val;
        }
    }
    return lens[256] != 0 && tree(lit, lens, nl) && tree(dist, lens + nl, nd);
}
static zip_small_result_t inflate(const uint8_t *p, uint32_t n, uint8_t *out, uint32_t cap,
                                  uint32_t *used, zip_cancel_fn cancel, void *ctx) {
    bitin_t b = {.p = p, .n = n};
    uint32_t at = 0;
    unsigned last;
    do {
        if (stop(cancel, ctx)) return ZIP_SMALL_CANCELLED;
        last = get(&b, 1);
        unsigned type = get(&b, 2);
        if (b.fail || type == 3) return ZIP_SMALL_INVALID;
        if (type == 0) {
            b.bits = 0;
            b.have = 0;
            unsigned len = get(&b, 16), inv = get(&b, 16);
            if (b.fail || (len ^ inv) != 65535u || len > cap - at) return ZIP_SMALL_INVALID;
            while (len--) {
                if ((at & 255u) == 0 && stop(cancel, ctx)) return ZIP_SMALL_CANCELLED;
                out[at++] = (uint8_t)get(&b, 8);
                if (b.fail) return ZIP_SMALL_INVALID;
            }
        } else {
            huff_t lit, dist;
            if (!huffman(&b, type, &lit, &dist)) return ZIP_SMALL_INVALID;
            uint32_t next_poll = at;
            for (;;) {
                if (checkpoint(cancel, ctx, at, &next_poll)) return ZIP_SMALL_CANCELLED;
                int s = symbol(&b, &lit);
                if (s < 0 || s > 285) return ZIP_SMALL_INVALID;
                if (s == 256) break;
                if (s < 256) {
                    if (at == cap) return ZIP_SMALL_LIMIT;
                    out[at++] = (uint8_t)s;
                } else {
                    unsigned l = (unsigned)s - 257;
                    unsigned len = lengths[l] + get(&b, lx[l]);
                    int ds = symbol(&b, &dist);
                    if (ds < 0 || ds >= 30) return ZIP_SMALL_INVALID;
                    unsigned d = distances[ds] + get(&b, dx[ds]);
                    if (b.fail || d > at || len > cap - at) return ZIP_SMALL_INVALID;
                    while (len--) {
                        out[at] = out[at - d];
                        at++;
                    }
                }
            }
        }
    } while (!last);
    if (b.fail || b.pos != n) return ZIP_SMALL_INVALID;
    *used = at;
    return ZIP_SMALL_OK;
}
typedef struct {
    uint8_t *window;
    uint32_t at, cap, crc;
    zip_write_fn write;
    void *ctx;
} streamout_t;
static bool emit(streamout_t *o, uint8_t byte) {
    if (o->at == o->cap) return false;
    o->window[o->at & 32767u] = byte;
    o->at++;
    if (!(o->at & 511u)) {
        uint8_t *p = o->window + ((o->at - 512u) & 32767u);
        o->crc = zip_crc_update(o->crc, p, 512);
        if (o->write && !o->write(o->ctx, p, 512)) return false;
    }
    return true;
}
zip_small_result_t zip_inflate_stream(zip_read_fn read, void *read_ctx, uint32_t packed,
                                      zip_write_fn write, void *write_ctx, uint32_t plain,
                                      uint32_t expected_crc, uint8_t *window, zip_cancel_fn cancel,
                                      void *cancel_ctx) {
    uint8_t input[512];
    bitin_t b = {.n = packed, .read = read, .ctx = read_ctx, .buf = input};
    streamout_t o = {
        .window = window, .cap = plain, .crc = 0xffffffffu, .write = write, .ctx = write_ctx};
    unsigned last;
    if (!read || !window) return ZIP_SMALL_INVALID;
    do {
        if (stop(cancel, cancel_ctx)) return ZIP_SMALL_CANCELLED;
        last = get(&b, 1);
        unsigned type = get(&b, 2);
        if (b.fail || type == 3) return ZIP_SMALL_INVALID;
        if (!type) {
            b.bits = 0;
            b.have = 0;
            unsigned len = get(&b, 16), inv = get(&b, 16);
            if (b.fail || (len ^ inv) != 65535u || len > plain - o.at) return ZIP_SMALL_INVALID;
            while (len--) {
                if (!(o.at & 511u) && stop(cancel, cancel_ctx)) return ZIP_SMALL_CANCELLED;
                uint8_t byte = (uint8_t)get(&b, 8);
                if (b.fail || !emit(&o, byte)) return ZIP_SMALL_INVALID;
            }
        } else {
            huff_t lit, dist;
            if (!huffman(&b, type, &lit, &dist)) return ZIP_SMALL_INVALID;
            uint32_t next_poll = o.at;
            for (;;) {
                if (checkpoint(cancel, cancel_ctx, o.at, &next_poll)) return ZIP_SMALL_CANCELLED;
                int sym = symbol(&b, &lit);
                if (sym < 0 || sym > 285) return ZIP_SMALL_INVALID;
                if (sym == 256) break;
                if (sym < 256) {
                    if (!emit(&o, (uint8_t)sym)) return ZIP_SMALL_INVALID;
                } else {
                    unsigned l = (unsigned)sym - 257u;
                    unsigned len = lengths[l] + get(&b, lx[l]);
                    int ds = symbol(&b, &dist);
                    if (ds < 0 || ds >= 30) return ZIP_SMALL_INVALID;
                    unsigned d = distances[ds] + get(&b, dx[ds]);
                    if (b.fail || d > o.at || len > plain - o.at) return ZIP_SMALL_INVALID;
                    while (len--) {
                        uint8_t byte = window[(o.at - d) & 32767u];
                        if (!emit(&o, byte)) return ZIP_SMALL_INVALID;
                    }
                }
            }
        }
    } while (!last);
    if (b.fail || b.pos != packed || o.at != plain) return ZIP_SMALL_INVALID;
    uint32_t tail = o.at & 511u;
    if (tail) {
        uint8_t *p = window + ((o.at - tail) & 32767u);
        o.crc = zip_crc_update(o.crc, p, tail);
        if (write && !write(write_ctx, p, tail)) return ZIP_SMALL_INVALID;
    }
    return ~o.crc == expected_crc ? ZIP_SMALL_OK : ZIP_SMALL_CRC;
}

zip_small_result_t zip_small_pack(const char *name, const uint8_t *data, uint32_t n, uint8_t *out,
                                  uint32_t cap, bool compress, uint32_t *written,
                                  zip_cancel_fn cancel, void *ctx) {
    if (!written || !name || !data || !out) return ZIP_SMALL_INVALID;
    *written = 0;
    if (n > ZIP_SMALL_FILE_MAX) return ZIP_SMALL_LIMIT;
    uint32_t nl = 0;
    while (nl < 128 && name[nl])
        nl++;
    if (!zip_safe_name((const uint8_t *)name, nl, true)) return ZIP_SMALL_INVALID;
    uint32_t overhead = 98u + 2u * nl;
    if (cap < overhead || n > cap - overhead) return ZIP_SMALL_LIMIT;
    if (stop(cancel, ctx)) return ZIP_SMALL_CANCELLED;
    uint32_t packed = n, method = 0, head = 30 + nl;
    if (compress && n) {
        uint32_t c = 0;
        zip_small_result_t r =
            deflate_fixed(data, n, out + head, cap - overhead, &c, true, cancel, ctx);
        if (r == ZIP_SMALL_CANCELLED) return r;
        if (r == ZIP_SMALL_OK && c < n) {
            packed = c;
            method = 8;
        }
    }
    if (!method && n) memcpy(out + head, data, n);
    uint32_t crc = crc32(data, n), cd = head + packed, cdsize = 46 + nl;
    memset(out, 0, 30);
    w32(out, 0x04034b50u);
    w16(out + 4, 20);
    w16(out + 8, method);
    w16(out + 12, 0x21);
    w32(out + 14, crc);
    w32(out + 18, packed);
    w32(out + 22, n);
    w16(out + 26, nl);
    memcpy(out + 30, name, nl);
    uint8_t *c = out + cd;
    memset(c, 0, 46);
    w32(c, 0x02014b50u);
    w16(c + 4, 20);
    w16(c + 6, 20);
    w16(c + 10, method);
    w16(c + 14, 0x21);
    w32(c + 16, crc);
    w32(c + 20, packed);
    w32(c + 24, n);
    w16(c + 28, nl);
    memcpy(c + 46, name, nl);
    uint8_t *e = c + cdsize;
    memset(e, 0, 22);
    w32(e, 0x06054b50u);
    w16(e + 8, 1);
    w16(e + 10, 1);
    w32(e + 12, cdsize);
    w32(e + 16, cd);
    *written = cd + cdsize + 22;
    return ZIP_SMALL_OK;
}
zip_small_result_t zip_small_extract_named(const uint8_t *z, uint32_t n, uint32_t entry,
                                           uint8_t *out, uint32_t cap, uint32_t *written,
                                           char name[128], bool *directory, zip_cancel_fn cancel,
                                           void *ctx) {
    if (!written || !z || !out || !entry) return ZIP_SMALL_INVALID;
    *written = 0;
    if (n > ZIP_SMALL_ARCHIVE_MAX) return ZIP_SMALL_LIMIT;
    if (n < 22) return ZIP_SMALL_INVALID;
    const uint8_t *e = z + n - 22;
    if (u32(e) != 0x06054b50u || u16(e + 4) || u16(e + 6) || u16(e + 20) ||
        u16(e + 8) != u16(e + 10))
        return ZIP_SMALL_UNSUPPORTED;
    uint32_t total = u16(e + 10), cd = u32(e + 16), size = u32(e + 12);
    if (total > 512 || entry > total || cd > n - 22 || size != n - 22 - cd || total * 46u > size)
        return ZIP_SMALL_INVALID;
    uint32_t at = cd;
    const uint8_t *selected = NULL;
    for (uint32_t i = 1; i <= total; i++) {
        if (stop(cancel, ctx)) return ZIP_SMALL_CANCELLED;
        if (n - 22 - at < 46) return ZIP_SMALL_INVALID;
        const uint8_t *c = z + at;
        uint32_t tail = (uint32_t)u16(c + 28) + u16(c + 30) + u16(c + 32);
        if (u32(c) != 0x02014b50u || u16(c + 34) || tail > n - 22 - at - 46)
            return ZIP_SMALL_INVALID;
        if (i == entry) selected = c;
        at += 46 + tail;
    }
    if (at != n - 22 || !selected) return ZIP_SMALL_INVALID;
    const uint8_t *c = selected;
    uint32_t flags = u16(c + 8), method = u16(c + 10), crc = u32(c + 16), packed = u32(c + 20),
             plain = u32(c + 24), nl = u16(c + 28), loc = u32(c + 42);
    uint32_t attrs = u32(c + 38), mode = (attrs >> 16) & 0170000u;
    bool dir = nl && c[46 + nl - 1] == '/';
    if ((flags & ~0x0806u) || (method != 0 && method != 8) || (!dir && (attrs & 0x10u)) ||
        ((c[5] == 3) && mode && mode != (dir ? 0040000u : 0100000u)) ||
        (dir && (!directory || !name || plain || nl < 2)) ||
        !zip_safe_name(c + 46, nl - (dir ? 1u : 0u), false))
        return ZIP_SMALL_UNSUPPORTED;
    if (plain > cap || plain > ZIP_SMALL_FILE_MAX) return ZIP_SMALL_LIMIT;
    if (loc > cd || cd - loc < 30) return ZIP_SMALL_INVALID;
    const uint8_t *h = z + loc;
    uint32_t skip = 30u + (uint32_t)u16(h + 26) + u16(h + 28);
    if (u32(h) != 0x04034b50u || u16(h + 6) != flags || u16(h + 8) != method ||
        u32(h + 14) != crc || u32(h + 18) != packed || u32(h + 22) != plain || u16(h + 26) != nl ||
        skip > cd - loc || packed > cd - loc - skip || memcmp(h + 30, c + 46, nl))
        return ZIP_SMALL_INVALID;
    if (stop(cancel, ctx)) return ZIP_SMALL_CANCELLED;
    uint32_t got = 0;
    zip_small_result_t r = ZIP_SMALL_OK;
    if (method == 0) {
        if (packed != plain) return ZIP_SMALL_INVALID;
        memcpy(out, h + skip, plain);
        got = plain;
    } else
        r = inflate(h + skip, packed, out, plain, &got, cancel, ctx);
    if (r != ZIP_SMALL_OK) return r;
    if (got != plain || crc32(out, got) != crc) return ZIP_SMALL_CRC;
    if (stop(cancel, ctx)) return ZIP_SMALL_CANCELLED;
    if (name) {
        memcpy(name, c + 46, nl - (dir ? 1u : 0u));
        name[nl - (dir ? 1u : 0u)] = 0;
    }
    if (directory) *directory = dir;
    *written = got;
    return ZIP_SMALL_OK;
}
zip_small_result_t zip_small_extract(const uint8_t *z, uint32_t n, uint32_t entry, uint8_t *out,
                                     uint32_t cap, uint32_t *written, zip_cancel_fn cancel,
                                     void *ctx) {
    return zip_small_extract_named(z, n, entry, out, cap, written, NULL, NULL, cancel, ctx);
}

zip_small_result_t zip_small_count(const uint8_t *z, uint32_t n, uint32_t *count) {
    if (!z || !count || n < 22 || n > ZIP_SMALL_ARCHIVE_MAX) return ZIP_SMALL_INVALID;
    const uint8_t *e = z + n - 22;
    if (u32(e) != 0x06054b50u || u16(e + 4) || u16(e + 6) || u16(e + 20) ||
        u16(e + 8) != u16(e + 10))
        return ZIP_SMALL_UNSUPPORTED;
    uint32_t cd = u32(e + 16), size = u32(e + 12), total = u16(e + 10);
    if (total > 512 || cd > n - 22 || size != n - 22 - cd || total * 46u > size)
        return ZIP_SMALL_INVALID;
    *count = total;
    return ZIP_SMALL_OK;
}

static unsigned fold(unsigned c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}
static bool equal_name(const uint8_t *a, const uint8_t *b, uint32_t n) {
    for (uint32_t i = 0; i < n; i++)
        if (fold(a[i]) != fold(b[i])) return false;
    return true;
}
zip_small_result_t zip_small_append(uint8_t *a, uint32_t cap, uint32_t *used, const uint8_t *s,
                                    uint32_t n) {
    uint32_t count;
    if (!a || !used || *used > cap || n > cap || zip_small_count(s, n, &count) != ZIP_SMALL_OK ||
        count != 1)
        return ZIP_SMALL_INVALID;
    uint32_t sl = u32(s + n - 6), sd = u32(s + n - 10);
    if (sd < 46 || u32(s + sl) != 0x02014b50u || u32(s + sl + 42) ||
        (uint32_t)u16(s + sl + 28) + 46 != sd)
        return ZIP_SMALL_INVALID;
    if (!*used) {
        memcpy(a, s, n);
        *used = n;
        return ZIP_SMALL_OK;
    }
    uint32_t oldcount;
    if (zip_small_count(a, *used, &oldcount) != ZIP_SMALL_OK || oldcount >= 512)
        return ZIP_SMALL_LIMIT;
    if (n - 22 > cap - *used) return ZIP_SMALL_LIMIT;
    uint32_t al = u32(a + *used - 6), ad = u32(a + *used - 10);
    uint32_t at = al, nl = u16(s + sl + 28);
    for (uint32_t i = 0; i < oldcount; i++) {
        if (at > *used - 22 || *used - 22 - at < 46 || u32(a + at) != 0x02014b50u)
            return ZIP_SMALL_INVALID;
        uint32_t sz = u16(a + at + 28);
        if (sz > *used - 22 - at - 46 || u16(a + at + 30) || u16(a + at + 32))
            return ZIP_SMALL_INVALID;
        if (sz == nl && equal_name(a + at + 46, s + sl + 46, nl)) return ZIP_SMALL_INVALID;
        at += 46 + sz;
    }
    if (at != *used - 22) return ZIP_SMALL_INVALID;
    memmove(a + al + sl, a + al, ad);
    memcpy(a + al, s, sl);
    uint8_t *c = a + al + sl + ad;
    memcpy(c, s + sl, sd);
    w32(c + 42, al);
    uint8_t *e = c + sd;
    memset(e, 0, 22);
    w32(e, 0x06054b50u);
    w16(e + 8, oldcount + 1);
    w16(e + 10, oldcount + 1);
    w32(e + 12, ad + sd);
    w32(e + 16, al + sl);
    *used += n - 22;
    return ZIP_SMALL_OK;
}

const char *zip_small_message(zip_small_result_t r) {
    switch (r) {
    case ZIP_SMALL_OK:
        return "Verified.";
    case ZIP_SMALL_LIMIT:
        return "Size limit or insufficient buffer.";
    case ZIP_SMALL_UNSUPPORTED:
        return "Unsupported ZIP format or name.";
    case ZIP_SMALL_CRC:
        return "CRC/size verification failed.";
    case ZIP_SMALL_CANCELLED:
        return "Cancelled.";
    default:
        return "Invalid ZIP structure or stream.";
    }
}
