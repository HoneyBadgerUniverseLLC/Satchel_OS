/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"

static void put(const mapp_api_t *a, const char *s) { a->display_print(s); }
static void number(const mapp_api_t *a, unsigned n) {
    unsigned hundreds = 0, tens = 0;
    while (n >= 100) { n -= 100; ++hundreds; }
    while (n >= 10) { n -= 10; ++tens; }
    char b[4] = {(char)('0' + hundreds), (char)('0' + tens), (char)('0' + n), 0};
    put(a, b);
}
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
    (void)argc; (void)argv;
    if (!a || a->version < 1 || a->size < offsetof(mapp_api_t, capabilities) ||
        !a->display_clear || !a->display_print || !a->keyboard_read) return -1;
    unsigned page = 0;
    for (;;) {
        a->display_clear(); put(a, "ASCII CHART  |  N next  P prev  Q quit\n\n");
        for (unsigned row = 0; row < 16; ++row) {
            unsigned code = page * 16 + row;
            put(a, "DEC "); number(a, code); put(a, "  HEX ");
            const char *hex = "0123456789ABCDEF";
            char h[3] = {hex[(code >> 4) & 15], hex[code & 15], 0};
            put(a, h); put(a, "  ");
            char glyph[2] = {(code >= 32 && code != 127) ? (char)code : '.', 0};
            put(a, glyph); put(a, "\n");
        }
        int key = a->keyboard_read();
        if (key == 'q' || key == 'Q' || key == 27) break;
        if ((key == 'n' || key == 'N') && page < 7) ++page;
        if ((key == 'p' || key == 'P') && page > 0) --page;
    }
    return 0;
}
