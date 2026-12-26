// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "mapp.h"
#ifdef SATCHEL_NATIVE_FILE_APPS
#include <stdlib.h>
#include "apps/native_file_apps.h"
#include "core/zip_small.h"
#endif

#ifdef SATCHEL_NATIVE_FILE_APPS
#define ZIP_MAX (4u * 1024u * 1024u + 65536u)
#else
#define ZIP_MAX (4u * 1024u * 1024u)
#endif
#define ENTRY_MAX 512u
#define EOCD_LEN 22u
static uint16_t le16(const uint8_t *p) {
    return (uint16_t)(p[0] | ((uint16_t)p[1] << 8));
}
static uint32_t le32(const uint8_t *p) {
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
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
    uint8_t block[512];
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
    uint8_t block[512];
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
            for (unsigned i = 0; i < n; i++)
                last[keep + i] = block[i];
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
            if (r >= 10) {
                r -= 10;
                q |= 1u << (unsigned)i;
            }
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
    if (count > ENTRY_MAX || offset > total - EOCD_LEN || size != total - EOCD_LEN - offset ||
        count * 46u > size)
        return -1;
    h = a->file_open(path, MAPP_FILE_READ);
    if (h < 0) return -1;
    result = skip(a, h, offset);
    uint32_t remaining = size;
    for (uint32_t i = 0; !result && i < count; i++) {
        if (remaining < sizeof header) {
            result = -1;
            break;
        }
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
#ifdef SATCHEL_NATIVE_FILE_APPS
        number(a, i + 1);
        a->display_print(" ");
        if (take > 18) {
            name[18] = 0;
            take = 18;
        }
#endif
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
            else
                a->display_clear();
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
            uint8_t trailing;
            if (!result && a->file_read(h, &trailing, 1) != 0) result = -1;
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
#ifdef SATCHEL_NATIVE_FILE_APPS
static bool cancel_zip(void *ctx) {
    return !alive((const mapp_api_t *)ctx);
}
static bool prompt(const mapp_api_t *a, const char *label, char *buf, uint32_t cap) {
    buf[0] = 0;
    buf[cap - 1] = 0;
    int32_t n = a->keyboard_read_line(label, buf, cap);
    buf[cap - 1] = 0;
    return n > 0 && (uint32_t)n < cap - 1;
}
static bool read_small(const mapp_api_t *a, const char *path, uint8_t *data, uint32_t cap,
                       uint32_t *used) {
    int32_t h = a->file_open(path, MAPP_FILE_READ);
    if (h < 0) return false;
    uint32_t n = 0;
    bool ok = true;
    while (n < cap) {
        if (!alive(a)) {
            ok = false;
            break;
        }
        uint32_t want = cap - n;
        if (want > 512) want = 512;
        int32_t got = a->file_read(h, data + n, want);
        if (got < 0 || (uint32_t)got > want) {
            ok = false;
            break;
        }
        if (!got) break;
        n += (uint32_t)got;
    }
    if (n == cap) {
        uint8_t extra;
        if (a->file_read(h, &extra, 1) != 0) ok = false;
    }
    if (a->file_close(h) != 0) ok = false;
    *used = n;
    return ok;
}
static void write_action(const mapp_api_t *a, int k) {
    bool extract = k == 'x' || k == 'X';
    char src[128], dst[128], which[8];
    uint32_t entry = 0;
    if (!prompt(a, extract ? "ZIP input: " : "Source file: ", src, sizeof src)) return;
    if (extract) {
        if (!prompt(a, "Entry number (1-512): ", which, sizeof which)) return;
        for (unsigned i = 0; which[i]; i++) {
            if (which[i] < '0' || which[i] > '9' || entry > 512u) return;
            entry = entry * 10u + (uint32_t)(which[i] - '0');
        }
        if (!entry || entry > 512) return;
    }
    if (!prompt(a, extract ? "New /output file: " : "New /archive.zip: ", dst, sizeof dst) ||
        dst[0] != '/')
        return;
    a->display_print("New output only. Y confirm.\n");
    int key = a->keyboard_read();
    if (key != 'y' && key != 'Y') return;
    uint32_t inc = extract ? ZIP_SMALL_ARCHIVE_MAX : ZIP_SMALL_FILE_MAX;
    uint32_t outc = extract ? ZIP_SMALL_FILE_MAX : ZIP_SMALL_ARCHIVE_MAX;
    uint8_t *in = malloc(inc), *out = malloc(outc);
    if (!in || !out) {
        free(in);
        free(out);
        a->display_print("Not enough RAM.\n");
        return;
    }
    uint32_t n, written;
    if (!read_small(a, src, in, inc, &n)) {
        a->display_print("Read failed, cancelled or too large.\n");
    } else {
        const char *base = src;
        for (const char *p = src; *p; p++)
            if (*p == '/') base = p + 1;
        zip_small_result_t r =
            extract ? zip_small_extract(in, n, entry, out, outc, &written, cancel_zip, (void *)a)
                    : zip_small_pack(base, in, n, out, outc, k == 'c' || k == 'C', &written,
                                     cancel_zip, (void *)a);
        if (r != ZIP_SMALL_OK) {
            a->display_print(zip_small_message(r));
            a->display_print("\n");
        } else if (!alive(a))
            a->display_print("Cancelled.\n");
        else {
            int32_t result = native_create_verified(dst, out, written);
            if (!result) a->display_print("Created; readback verified.\n");
            else if (result == -2)
                a->display_print("Readback failed; inspect output.\n");
            else if (result == -3)
                a->display_print("Destination exists; unchanged.\n");
            else
                a->display_print("Create failed; inspect destination.\n");
        }
    }
    free(out);
    free(in);
}
/* Batch creation: bounded aggregate archive, repeated absolute input paths.
 * A dot finishes input. No output created unless all entries pack successfully. */
static void batch_pack(const mapp_api_t *a) {
    char dst[128], src[128];
    if (!prompt(a, "New /archive.zip: ", dst, sizeof dst) || dst[0] != '/') return;
    const uint32_t single_cap = ZIP_SMALL_FILE_MAX + 352u;
    uint8_t *archive = malloc(ZIP_SMALL_ARCHIVE_MAX), *single = malloc(single_cap);
    uint8_t *data = malloc(ZIP_SMALL_FILE_MAX);
    if (!archive || !single || !data) {
        a->display_print("Not enough RAM.\n");
        goto done;
    }
    uint32_t used = 0, count = 0;
    for (;;) {
        if (!prompt(a, "Source file (. = done): ", src, sizeof src)) goto done;
        if (src[0] == '.' && !src[1]) break;
        if (src[0] != '/') {
            a->display_print("Use an absolute path.\n");
            goto done;
        }
        uint32_t n, packed;
        if (!read_small(a, src, data, ZIP_SMALL_FILE_MAX, &n)) {
            a->display_print("Read failed, cancelled or too large.\n");
            goto done;
        }
        const char *base = src;
        for (const char *q = src; *q; q++)
            if (*q == '/') base = q + 1;
        zip_small_result_t r =
            zip_small_pack(base, data, n, single, single_cap, true, &packed, cancel_zip, (void *)a);
        if (r == ZIP_SMALL_OK)
            r = zip_small_append(archive, ZIP_SMALL_ARCHIVE_MAX, &used, single, packed);
        if (r != ZIP_SMALL_OK) {
            a->display_print(zip_small_message(r));
            a->display_print("\n");
            goto done;
        }
        count++;
    }
    if (!count) goto done;
    number(a, count);
    a->display_print(" files. Y create ZIP.\n");
    int k = a->keyboard_read();
    if (k == 'y' || k == 'Y') {
        int32_t r = native_create_verified(dst, archive, used);
        a->display_print(!r        ? "Batch ZIP created; readback verified.\n"
                         : r == -3 ? "Destination exists; unchanged.\n"
                                   : "Create failed; inspect output.\n");
    }
done:
    free(data);
    free(single);
    free(archive);
}
static bool output_path(char path[128], const char *root, const char *name) {
    unsigned n = 0, m = 0;
    while (root[n])
        n++;
    while (name[m])
        m++;
    if (!n || !m || n + 1 + m >= 128 || root[n - 1] == '/') return false;
    unsigned start = 1;
    for (unsigned i = 1; i <= n; i++) {
        if (i == n || root[i] == '/') {
            if (i == start || root[i - 1] == '.' || root[i - 1] == ' ') return false;
            start = i + 1;
        } else if (root[i] < 32 || root[i] == '\\' || root[i] == ':')
            return false;
    }
    for (unsigned i = 0; i < n; i++)
        path[i] = root[i];
    path[n++] = '/';
    for (unsigned i = 0; i <= m; i++)
        path[n + i] = name[i];
    return true;
}
static void batch_extract(const mapp_api_t *a) {
    char src[128], root[128], name[128], path[128];
    if (!prompt(a, "ZIP input: ", src, sizeof src) ||
        !prompt(a, "New /output directory: ", root, sizeof root) || root[0] != '/' || !root[1])
        return;
    if (!a->file_mkdir) return;
    uint8_t *archive = malloc(ZIP_SMALL_ARCHIVE_MAX), *data = malloc(ZIP_SMALL_FILE_MAX);
    if (!archive || !data) {
        a->display_print("Not enough RAM.\n");
        goto done;
    }
    uint32_t n, count, written;
    if (!read_small(a, src, archive, ZIP_SMALL_ARCHIVE_MAX, &n)) {
        a->display_print("Read failed, cancelled or too large.\n");
        goto done;
    }
    zip_small_result_t r = zip_small_count(archive, n, &count);
    if (r != ZIP_SMALL_OK || !count) {
        a->display_print("Invalid or empty ZIP.\n");
        goto done;
    }
    // Verify every member and every output path before creating the destination.
    for (uint32_t i = 1; i <= count; i++) {
        bool dir;
        r = zip_small_extract_named(archive, n, i, data, ZIP_SMALL_FILE_MAX, &written, name, &dir,
                                    cancel_zip, (void *)a);
        if (r != ZIP_SMALL_OK || !output_path(path, root, name)) {
            a->display_print(r != ZIP_SMALL_OK ? zip_small_message(r) : "Output path too long.");
            a->display_print("\n");
            goto done;
        }
    }
    number(a, count);
    a->display_print(" verified entries. Y extract to new dir.\n");
    int k = a->keyboard_read();
    if (k != 'y' && k != 'Y') goto done;
    if (a->file_mkdir(root)) {
        a->display_print("Cannot create new directory.\n");
        goto done;
    }
    uint32_t completed = 0;
    for (uint32_t i = 1; i <= count; i++) {
        bool dir;
        r = zip_small_extract_named(archive, n, i, data, ZIP_SMALL_FILE_MAX, &written, name, &dir,
                                    cancel_zip, (void *)a);
        if (r != ZIP_SMALL_OK || !output_path(path, root, name)) break;
        bool ok = true;
        unsigned start = 0;
        while (root[start])
            start++;
        for (unsigned j = start + 1; path[j]; j++) {
            if (path[j] != '/') continue;
            path[j] = 0;
            if (native_ensure_directory(path)) ok = false;
            path[j] = '/';
            if (!ok) break;
        }
        if (!ok ||
            (dir ? native_ensure_directory(path) : native_create_verified(path, data, written)))
            break;
        completed++;
    }
    number(a, completed);
    a->display_print(completed == count ? " entries extracted and verified.\n"
                                        : " entries extracted; stopped. Inspect new directory.\n");
done:
    free(data);
    free(archive);
}
#define mapp_main satchel_zipdesk_main
#endif
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
    (void)argc;
    (void)argv;
    const uint32_t need = MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_FILES | MAPP_CAP_YIELD;
    if (!a || a->version < 2 || a->size < sizeof(*a) || !a->capabilities ||
        (a->capabilities() & need) != need || !a->display_clear || !a->display_print ||
        !a->keyboard_read || !a->keyboard_try_read || !a->keyboard_read_line || !a->file_open ||
        !a->file_read || !a->file_close || !a->yield)
        return -1;
    for (;;) {
        a->display_clear();
#ifdef SATCHEL_NATIVE_FILE_APPS
        a->display_print("ZIP DESK\nL list  X extract entry  Q exit\nC compress  S create stored "
                         "ZIP\nB batch compress  A extract all\nP large file  T archive tree\nE "
                         "extract large ZIP\n");
#else
        a->display_print(
            "ZIP DESK / list archive\nS stored  D deflate  E encrypted\nL list  Q exit\n");
#endif
        int k = a->keyboard_read();
        if (quit(k)) return 0;
#ifdef SATCHEL_NATIVE_FILE_APPS
        if (k == 'p' || k == 'P' || k == 't' || k == 'T' || k == 'e' || k == 'E') {
            if (k == 'e' || k == 'E') native_zip_stream_extract(a);
            else
                native_zip_stream_pack(a, k == 't' || k == 'T');
            a->display_print("Any key: menu\n");
            if (quit(a->keyboard_read())) return 0;
            continue;
        }
        if (k == 'b' || k == 'B' || k == 'a' || k == 'A') {
            if (k == 'b' || k == 'B') batch_pack(a);
            else
                batch_extract(a);
            a->display_print("Any key: menu\n");
            if (quit(a->keyboard_read())) return 0;
            continue;
        }
        if (k == 'x' || k == 'X' || k == 'c' || k == 'C' || k == 's' || k == 'S') {
            write_action(a, k);
            a->display_print("Any key: menu\n");
            if (quit(a->keyboard_read())) return 0;
            continue;
        }
#endif
        if (k != 'l' && k != 'L') continue;
        char path[128];
        path[0] = 0;
        int32_t n = a->keyboard_read_line("ZIP file: ", path, sizeof path);
        path[sizeof path - 1] = 0;
        if (n <= 0 || n >= (int32_t)sizeof path - 1) continue;
        a->display_clear();
        int result = list(a, path);
        if (result == -2) a->display_print("Cancelled.\n");
        else if (result)
            a->display_print("Unsupported or invalid archive.\n");
        a->display_print("Any key: menu\n");
        if (quit(a->keyboard_read())) return 0;
    }
}
