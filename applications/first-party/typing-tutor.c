/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"

static void say(const mapp_api_t *a, const char *s) { a->display_print(s); }
static unsigned length(const char *s) { unsigned n = 0; while (s[n]) ++n; return n; }
static void number(const mapp_api_t *a, unsigned n) {
    unsigned hundreds = 0, tens = 0;
    while (n >= 100) { n -= 100; ++hundreds; }
    while (n >= 10) { n -= 10; ++tens; }
    char b[4] = {(char)('0' + hundreds), (char)('0' + tens), (char)('0' + n), 0};
    say(a, b);
}
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
    (void)argc; (void)argv;
    if (!a || a->version < 1 || a->size < offsetof(mapp_api_t, capabilities) ||
        !a->display_clear || !a->display_print || !a->keyboard_read_line) return -1;
    static const char *const lessons[] = {
        "THE QUICK BROWN FOX", "SATCHEL MAKES A FINE LITTLE COMPUTER",
        "SMALL PROGRAMS CAN DO USEFUL THINGS"
    };
    unsigned lesson = 0;
    for (;;) {
        const char *target = lessons[lesson];
        char typed[64];
        a->display_clear(); say(a, "TYPING TUTOR\nN next lesson  Q quit\n\nCopy this line:\n");
        say(a, target); say(a, "\n\nType it, then press Enter:\n> ");
        if (a->keyboard_read_line("", typed, sizeof(typed)) < 0) return 0;
        if ((typed[0] == 'q' || typed[0] == 'Q') && typed[1] == 0) return 0;
        unsigned total = length(target), matched = 0;
        for (unsigned i = 0; i < total; ++i) if (typed[i] == target[i]) ++matched;
        unsigned score = 0, scaled = matched * 100u;
        while (total && (score + 1u) * total <= scaled && score < 100u) ++score;
        a->display_clear(); say(a, "RESULT\nMatched: "); number(a, matched);
        say(a, " / "); number(a, total); say(a, "\nAccuracy: "); number(a, score);
        say(a, "%\n\nN next lesson  Q quit\n");
        int key = a->keyboard_read();
        if (key == 'q' || key == 'Q' || key == 27) return 0;
        if (lesson < 2) ++lesson; else lesson = 0;
    }
}
