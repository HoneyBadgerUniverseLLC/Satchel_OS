// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "mapp.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int32_t mapp_main(const mapp_api_t *, int32_t, char **);
static const char *keys, *path;
static unsigned at, opens, closes, polls, cancel_at, read_limit;
static FILE *file;
static void clear(void) { puts("[clear]"); }
static void print(const char *s) { fputs(s, stdout); }
static void color(uint32_t f, uint32_t b) {(void)f; (void)b;}
static void cursor(int32_t x, int32_t y) {
    assert(x >= 0 && x < 40 && y >= 0 && y < 20);
    printf("\n[%d,%d]", (int)x, (int)y);
}
static int32_t cols(void) { return 40; }
static int32_t rows(void) { return 20; }
static int32_t key(void) { assert(keys[at]); return (unsigned char)keys[at++]; }
static int32_t poll(void) { return ++polls == cancel_at ? 'q' : -1; }
static uint32_t caps(void) {
    return MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_FILES | MAPP_CAP_YIELD;
}
static void yield_mock(void) {}
static int32_t line(const char *prompt, char *buf, uint32_t cap) {
    (void)prompt;
    assert(path && strlen(path) + 1 < cap);
    strcpy(buf, path);
    return (int32_t)strlen(path);
}
static int32_t files(const char *dir, mapp_dir_entry_fn cb, void *ctx) {
    printf("\n[LIST %s]", dir);
    if (!strcmp(dir, "/")) {
        cb(".", NULL, 0, 1, ctx);
        cb("..", NULL, 0, 1, ctx);
        cb("DOCS", "Documents", 0, 1, ctx);
        cb("BROKEN", "Unavailable", 0, 1, ctx);
        cb("EMPTY", NULL, 0, 1, ctx);
        cb("BAD/NAME", NULL, 0, 1, ctx);
        for (unsigned i = 0; i < 20; i++) {
            char name[13];
            snprintf(name, sizeof name, "FILE%02u.TXT", i);
            cb(name, NULL, i, 0, ctx);
        }
        return 0;
    }
    if (!strcmp(dir, "/DOCS")) {
        cb("NOTE.TXT", "A long note name.txt", 10, 0, ctx);
        return 0;
    }
    if (!strcmp(dir, "/EMPTY")) return 0;
    return -1;
}
static int32_t open_mock(const char *p, uint32_t flags) {
    assert(flags == MAPP_FILE_READ && !file);
    file = fopen(p, "rb");
    if (!file) return -1;
    opens++;
    return 0;
}
static int32_t read_mock(int32_t h, void *buf, uint32_t n) {
    assert(h == 0 && file);
    if (n > read_limit) n = read_limit;
    size_t got = fread(buf, 1, n, file);
    return ferror(file) ? -1 : (int32_t)got;
}
static int32_t close_mock(int32_t h) {
    assert(h == 0 && file);
    int result = fclose(file);
    file = NULL;
    closes++;
    return result;
}
int main(int argc, char **argv) {
    assert(argc >= 2);
    keys = argv[1];
    path = argc >= 3 ? argv[2] : NULL;
    cancel_at = argc >= 4 ? (unsigned)strtoul(argv[3], NULL, 10) : 0;
    read_limit = argc >= 5 ? (unsigned)strtoul(argv[4], NULL, 10) : 73;
    assert(read_limit > 0);
    const mapp_api_t api = {
        .version=3, .size=sizeof(api), .capabilities=caps,
        .display_clear=clear, .display_print=print, .display_set_color=color,
        .display_set_cursor=cursor, .display_columns=cols, .display_rows=rows,
        .keyboard_read=key, .keyboard_try_read=poll, .keyboard_read_line=line,
        .file_list=files, .file_open=open_mock, .file_read=read_mock,
        .file_close=close_mock, .yield=yield_mock,
    };
    assert(mapp_main(NULL, 0, NULL) == -1);
    assert(mapp_main(&api, 0, NULL) == 0);
    assert(!file && opens == closes && keys[at] == 0);
    printf("\n[opens=%u closes=%u]\n", opens, closes);
    return 0;
}
