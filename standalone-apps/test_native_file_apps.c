#define _DARWIN_C_SOURCE 1
#define _DEFAULT_SOURCE 1
// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "apps/native_file_apps.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>
static const char *keys;
static char **inputs;
static unsigned ki, li, argc_inputs, opens, closes;
static FILE *fp;
static void clear(void) {}
static void print(const char *s) {
    fputs(s, stdout);
}
static void cursor(int32_t x, int32_t y) {
    assert(x >= 0 && x < 40 && y >= 0 && y < 20);
}
static void color(uint32_t f, uint32_t b) {
    (void)f;
    (void)b;
}
static int32_t cols(void) {
    return 40;
}
static int32_t rows(void) {
    return 20;
}
static int32_t key(void) {
    assert(keys[ki]);
    return (unsigned char)keys[ki++];
}
static int32_t poll(void) {
    return -1;
}
static void yield_mock(void) {}
static uint32_t caps(void) {
    return MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_FILES | MAPP_CAP_YIELD;
}
static int32_t line(const char *label, char *buf, uint32_t cap) {
    (void)label;
    assert(li < argc_inputs);
    const char *p = inputs[li++];
    assert(strlen(p) + 1 < cap);
    strcpy(buf, p);
    return (int32_t)strlen(p);
}
static const char *mapped(const char *path, char buf[512]) {
    const char *base = getenv("SATCHEL_TEST_ROOT");
    if (!base) return path;
    assert(snprintf(buf, 512, "%s%s", base, path) < 512);
    return buf;
}
static int32_t real_list(const char *dir, mapp_dir_entry_fn cb, void *ctx) {
    char buf[512];
    const char *path = mapped(dir, buf);
    struct dirent **entries = NULL;
    int count = scandir(path, &entries, NULL, alphasort);
    if (count < 0) return -1;
    int result = 0;
    for (int i = 0; i < count; i++) {
        struct dirent *ent = entries[i];
        if (strcmp(ent->d_name, ".") && strcmp(ent->d_name, "..")) {
            char child[1024];
            struct stat st;
            snprintf(child, sizeof child, "%s/%s", path, ent->d_name);
            if (stat(child, &st) || (!S_ISREG(st.st_mode) && !S_ISDIR(st.st_mode))) result = -1;
            else
                cb(ent->d_name, NULL, (uint32_t)st.st_size, S_ISDIR(st.st_mode), ctx);
        }
        free(ent);
    }
    free(entries);
    return result;
}
static int32_t list(const char *dir, mapp_dir_entry_fn cb, void *ctx) {
#ifndef TEST_COMMANDER
    return real_list(dir, cb, ctx);
#else
    if (getenv("SATCHEL_TEST_ROOT")) return real_list(dir, cb, ctx);
    if (!strcmp(dir, "/")) {
        cb("DOCS", NULL, 0, 1, ctx);
        cb("LONGNA~1", "Long name.txt", 55, 0, ctx);
        cb("EXTRA.TXT", NULL, 4, 0, ctx);
        cb("FOLDER", NULL, 0, 1, ctx);
        for (unsigned i = 0; i < 15; i++) {
            char name[13];
            snprintf(name, sizeof name, "ITEM%02u.TXT", i);
            cb(name, NULL, 2, 0, ctx);
        }
        return 0;
    }
    if (!strcmp(dir, "/DOCS")) return 0;
    return -1;
#endif
}
static int32_t open_file(const char *p, uint32_t flags) {
    assert(!fp && flags == MAPP_FILE_READ);
    char buf[512];
    fp = fopen(mapped(p, buf), "rb");
    if (!fp) return -1;
    opens++;
    return 0;
}
static int32_t read_file(int32_t h, void *buf, uint32_t cap) {
    assert(h == 0 && fp);
    size_t n = fread(buf, 1, cap, fp);
    return ferror(fp) ? -1 : (int32_t)n;
}
static int32_t close_file(int32_t h) {
    assert(h == 0 && fp);
    int r = fclose(fp);
    fp = NULL;
    closes++;
    return r;
}
const char *native_file_transfer(const char *src, const char *dst, bool move, bool directory,
                                 bool *ok) {
    assert((!strcmp(src, "/LONGNA~1") && !strcmp(dst, "/DOCS/Long name.txt") && !directory) ||
           (!strcmp(src, "/EXTRA.TXT") && !strcmp(dst, "/DOCS/EXTRA.TXT") && !directory) ||
           (!strcmp(src, "/FOLDER") && !strcmp(dst, "/DOCS/FOLDER") && directory) ||
           (!strcmp(src, "/ITEM14.TXT") && !strcmp(dst, "/DOCS/ITEM14.TXT") && !directory));
    *ok = true;
    printf("\n[transfer %s]\n", move ? "move" : "copy");
    return "verified test";
}
static int32_t mkdir_mock(const char *path) {
    char buf[512];
    return mkdir(mapped(path, buf), 0700);
}
int32_t native_ensure_directory(const char *path) {
    if (!mkdir_mock(path)) return 0;
    struct stat st;
    char buf[512];
    return errno == EEXIST && !stat(mapped(path, buf), &st) && S_ISDIR(st.st_mode) ? 0 : -1;
}
int32_t native_create_verified(const char *path, const uint8_t *bytes, uint32_t len) {
    char buf[512];
    FILE *out = fopen(mapped(path, buf), "wbx");
    if (!out) return -3;
    assert(fwrite(bytes, 1, len, out) == len);
    assert(fclose(out) == 0);
    return 0;
}
int32_t native_zip_size(int32_t h) {
    assert(h == 0 && fp);
    long pos = ftell(fp);
    assert(pos >= 0 && !fseek(fp, 0, SEEK_END));
    long n = ftell(fp);
    assert(n >= 0 && !fseek(fp, pos, SEEK_SET));
    return (int32_t)n;
}
bool native_zip_seek(int32_t h, uint32_t offset) {
    assert(h == 0 && fp);
    return !fseek(fp, (long)offset, SEEK_SET);
}
bool native_zip_append(const char *path, uint32_t offset, const uint8_t *data, uint32_t len) {
    struct stat st;
    char buf[512];
    path = mapped(path, buf);
    if (stat(path, &st) || st.st_size != offset) return false;
    FILE *out = fopen(path, "ab");
    if (!out) return false;
    bool ok = fwrite(data, 1, len, out) == len;
    if (fclose(out)) ok = false;
    return ok;
}
int main(int argc, char **argv) {
    assert(argc >= 2);
    keys = argv[1];
    inputs = argv + 2;
    argc_inputs = (unsigned)(argc - 2);
    const mapp_api_t a = {.version = 3,
                          .size = sizeof(a),
                          .capabilities = caps,
                          .display_clear = clear,
                          .display_print = print,
                          .display_set_cursor = cursor,
                          .display_set_color = color,
                          .display_columns = cols,
                          .display_rows = rows,
                          .keyboard_read = key,
                          .keyboard_try_read = poll,
                          .keyboard_read_line = line,
                          .file_list = list,
                          .file_mkdir = mkdir_mock,
                          .file_open = open_file,
                          .file_read = read_file,
                          .file_close = close_file,
                          .yield = yield_mock};
#ifdef TEST_COMMANDER
    assert(!satchel_commander_main(&a, 0, NULL));
#else
    assert(!satchel_zipdesk_main(&a, 0, NULL));
#endif
    assert(keys[ki] == 0 && li == argc_inputs && !fp && opens == closes);
    return 0;
}
