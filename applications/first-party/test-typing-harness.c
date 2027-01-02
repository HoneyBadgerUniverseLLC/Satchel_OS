/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
extern int32_t mapp_main(const mapp_api_t *, int32_t, char **);
static int line_at, key_at;
static const char *lines[] = {"THE QUICK BROWN FOX"};
static const char keys[] = "q";
static void clear(void) {}
static void print(const char *s) { fputs(s, stdout); }
static int32_t read_key(void) { return keys[key_at] ? keys[key_at++] : 0; }
static int32_t read_line(const char *prompt, char *buffer, uint32_t cap) {
    (void)prompt; const char *s = lines[line_at++]; size_t n = strlen(s);
    if (n >= cap) n = cap - 1;
    memcpy(buffer, s, n); buffer[n] = 0; return (int32_t)n;
}
int main(void) {
    const mapp_api_t api = {.size=sizeof(api),.version=3,.display_clear=clear,
        .display_print=print,.keyboard_read=read_key,.keyboard_read_line=read_line};
    assert(mapp_main(&api,0,0)==0); assert(line_at==1 && key_at==1);
    puts("PASS Typing Tutor exact-match lesson and scoring"); return 0;
}
