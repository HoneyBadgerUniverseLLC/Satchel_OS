// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "mapp.h"

#define ZIP_MAX (4u * 1024u * 1024u)
#define ENTRY_MAX 512u
#define EOCD_LEN 22u
static uint8_t block[512];
static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static bool quit(int k) {
    return k == 'q' || k == 'Q' || k == 27 || k == 3;
}
static bool alive(const mapp_api_t *a) {
    a->yield();
    return !quit(a->keyboard_try_read());
}
// Return 0 success, -1 error, -2 cancelled.
static int exact(const mapp_api_t *a, int32_t h, uint8_t *dst, uint32_t n) {
    while (n) {
        if (!alive(a)) return -2;
        int32_t got = a->file_read(h, dst, n);
        if (got <= 0 || (uint32_t)got > n) return -1;
        dst += got;
        n -= (uint32_t)got;
    }
    return 0;
}
static int skip(const mapp_api_t *a, int32_t h, uint32_t n) {
    while (n) {
        uint32_t take = n > sizeof block ? sizeof block : n;
        int status = exact(a, h, block, take);
        if (status) return status;
        n -= take;
    }
    return 0;
}
// Read only the final 22 bytes, refusing archives larger than our scan budget.
static int tail(const mapp_api_t *a, int32_t h, uint8_t *last, uint32_t *total) {
    *total = 0;
    unsigned have = 0;
    for (;;) {
        if (!alive(a)) return -2;
        int32_t got = a->file_read(h, block, sizeof block);
        if (got < 0 || (uint32_t)got > sizeof block) return -1;
        if (!got) return have == EOCD_LEN ? 0 : -1;
        uint32_t n = (uint32_t)got;
        if (n > ZIP_MAX - *total) return -1;
        *total += n;
        if (n >= EOCD_LEN) {
            for (unsigned i = 0; i < EOCD_LEN; i++)
                last[i] = block[n - EOCD_LEN + i];
            have = EOCD_LEN;
        } else {
            unsigned keep = have < EOCD_LEN - n ? have : EOCD_LEN - n;
            for (unsigned i = 0; i < keep; i++)
                last[i] = last[have - keep + i];
            for (unsigned i = 0; i < n; i++) last[keep + i] = block[i];
            have = keep + n;
        }
    }
}
static void number(const mapp_api_t *a, uint32_t v) {
    char s[11];
    unsigned p = 10;
    s[p] = 0;
    do {
        uint32_t q = 0, r = 0;
        for (int i = 31; i >= 0; i--) {
            r = (r << 1) | ((v >> (unsigned)i) & 1u);
            if (r >= 10) { r -= 10; q |= 1u << (unsigned)i; }
        }
        s[--p] = (char)('0' + r);
        v = q;
    } while (v);
    a->display_print(s + p);
}
static int list(const mapp_api_t *a, const char *path) {
    uint8_t end[EOCD_LEN], header[46], name[24];
    uint32_t total;
    int32_t h = a->file_open(path, MAPP_FILE_READ);
    if (h < 0) return -1;
    int result = tail(a, h, end, &total);
    if (a->file_close(h) != 0 && !result) result = -1;
    if (result) return result;
    // Single-disk, classic ZIP, no archive comment. No writes or inflation.
    if (le32(end) != 0x06054b50u || le16(end + 4) || le16(end + 6) ||
        le16(end + 8) != le16(end + 10) || le16(end + 20))
        return -1;
    uint32_t count = le16(end + 10), size = le32(end + 12), offset = le32(end + 16);
    if (count > ENTRY_MAX || offset > total - EOCD_LEN ||
        size != total - EOCD_LEN - offset || count * 46u > size)
        return -1;
    h = a->file_open(path, MAPP_FILE_READ);
    if (h < 0) return -1;
    result = skip(a, h, offset);
    uint32_t remaining = size;
    for (uint32_t i = 0; !result && i < count; i++) {
        if (remaining < sizeof header) { result = -1; break; }
        result = exact(a, h, header, sizeof header);
        if (result) break;
        remaining -= sizeof header;
        uint32_t names = le16(header + 28), extra = le16(header + 30);
        uint32_t comment = le16(header + 32);
        uint32_t packed = le32(header + 20), unpacked = le32(header + 24);
        uint32_t local = le32(header + 42);
        if (le32(header) != 0x02014b50u || !names || le16(header + 34) ||
            names + extra + comment > remaining || offset < 30u || local > offset - 30u ||
            packed == UINT32_MAX || unpacked == UINT32_MAX) {
            result = -1;
            break;
        }
        uint32_t take = names < sizeof name - 1 ? names : sizeof name - 1;
        result = exact(a, h, name, take);
        if (!result) result = skip(a, h, names - take + extra + comment);
        if (result) break;
        remaining -= names + extra + comment;
        for (uint32_t j = 0; j < take; j++)
            if (name[j] < 32 || name[j] > 126) name[j] = '?';
        name[take] = 0;
        a->display_print((const char *)name);
        if (names > take) a->display_print("~");
        a->display_print(" ");
        number(a, unpacked);
        uint32_t flags = le16(header + 8), method = le16(header + 10);
        a->display_print(flags & 1u ? " E" : method == 0 ? " S" : method == 8 ? " D" : " ?");
        a->display_print("\n");
        if ((i & 7u) == 7u && i + 1 < count) {
            a->display_print("Any key: more; Q: stop\n");
            if (quit(a->keyboard_read())) result = -2;
            else a->display_clear();
        }
    }
    if (!result && remaining) result = -1;
    // Re-read EOCD to detect size/header changes between passes.
    if (!result) {
        uint8_t again[EOCD_LEN];
        result = exact(a, h, again, sizeof again);
        if (!result) {
            for (unsigned i = 0; i < sizeof again; i++)
                if (again[i] != end[i]) result = -1;
            if (!result && a->file_read(h, block, 1) != 0) result = -1;
        }
    }
    if (a->file_close(h) != 0 && !result) result = -1;
    if (!result) {
        a->display_print("Directory entries: ");
        number(a, count);
        a->display_print("\nPayloads NOT verified.\n");
    }
    return result;
}
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
    (void)argc;
    (void)argv;
    const uint32_t need = MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_FILES | MAPP_CAP_YIELD;
    if (!a || a->version < 2 || a->size < sizeof(*a) || !a->capabilities ||
        (a->capabilities() & need) != need || !a->display_clear ||
        !a->display_print || !a->keyboard_read || !a->keyboard_try_read ||
        !a->keyboard_read_line || !a->file_open || !a->file_read ||
        !a->file_close || !a->yield)
        return -1;
    for (;;) {
        a->display_clear();
        a->display_print("ZIP DESK / list archive\nS stored  D deflate  E encrypted\nL list  Q exit\n");
        int k = a->keyboard_read();
        if (quit(k)) return 0;
        if (k != 'l' && k != 'L') continue;
        char path[128];
        path[0] = 0;
        int32_t n = a->keyboard_read_line("ZIP file: ", path, sizeof path);
        path[sizeof path - 1] = 0;
        if (n <= 0 || n >= (int32_t)sizeof path - 1) continue;
        a->display_clear();
        int result = list(a, path);
        if (result == -2) a->display_print("Cancelled.\n");
        else if (result) a->display_print("Unsupported or invalid archive.\n");
        a->display_print("Any key: menu\n");
        if (quit(a->keyboard_read())) return 0;
    }
}
