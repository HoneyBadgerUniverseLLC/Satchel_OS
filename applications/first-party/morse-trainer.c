/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"

static const char *const code[36] = {
    ".-", "-...", "-.-.", "-..", ".", "..-.", "--.", "....", "..", ".---",
    "-.-", ".-..", "--", "-.", "---", ".--.", "--.-", ".-.", "...", "-",
    "..-", "...-", ".--", "-..-", "-.--", "--..", "-----", ".----", "..---",
    "...--", "....-", ".....", "-....", "--...", "---..", "----."
};
static void say(const mapp_api_t *a, const char *s) { a->display_print(s); }
static void gap(const mapp_api_t *a, uint32_t ms) { if (a->timer_sleep) a->timer_sleep(ms); }
static void tone(const mapp_api_t *a, int dash) {
    if (a->audio_tone) (void)a->audio_tone(650, dash ? 240 : 80);
    gap(a, dash ? 300 : 140);
}
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
    (void)argc; (void)argv;
    if (!a || a->version < 2 || a->size < offsetof(mapp_api_t, audio_stop) + sizeof(a->audio_stop) ||
        !a->display_clear || !a->display_print || !a->keyboard_read_line ||
        !a->capabilities || !a->timer_sleep || !a->audio_tone || !a->audio_stop) return -1;
    uint32_t caps = (a->version >= 2 && a->capabilities) ? a->capabilities() : 0;
    if (!(caps & MAPP_CAP_AUDIO)) { a->display_clear(); say(a, "Morse Trainer needs audio support.\nQ to exit."); (void)a->keyboard_read(); return 0; }
    char text[25];
    a->display_clear(); say(a, "MORSE TRAINER\nEnter letters/digits (24 max).\nQ alone exits.\n> ");
    if (a->keyboard_read_line("", text, sizeof(text)) < 0) return 0;
    if ((text[0] == 'q' || text[0] == 'Q') && text[1] == 0) return 0;
    a->display_clear(); say(a, "TRANSMITTING MORSE\n\n");
    for (unsigned i = 0; text[i] && i < 24; ++i) {
        char c = text[i]; unsigned index;
        if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
        if (c >= 'A' && c <= 'Z') index = (unsigned)(c - 'A');
        else if (c >= '0' && c <= '9') index = 26u + (unsigned)(c - '0');
        else { gap(a, 300); continue; }
        say(a, code[index]); say(a, " ");
        for (const char *p = code[index]; *p; ++p) tone(a, *p == '-');
        gap(a, 180);
        if (a->yield) a->yield();
    }
    if (a->audio_stop) a->audio_stop();
    say(a, "\n\nDone. Press any key."); (void)a->keyboard_read();
    return 0;
}
