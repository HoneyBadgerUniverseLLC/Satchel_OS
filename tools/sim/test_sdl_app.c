/* Independent host simulator SDL integration probe; not a firmware app. */
#include "mapp.h"

#include <SDL.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(test)                                                                              \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "assertion failed: %s (line %d)\n", #test, __LINE__);                  \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static void push_key(SDL_Keycode sym, Uint16 mod, Uint8 repeat) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_KEYDOWN;
    event.key.type = SDL_KEYDOWN;
    event.key.state = SDL_PRESSED;
    event.key.repeat = repeat;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    event.key.keysym.sym = sym;
    event.key.keysym.mod = mod;
    (void)SDL_PushEvent(&event);
}

static void push_keyup(SDL_Keycode sym) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_KEYUP;
    event.key.type = SDL_KEYUP;
    event.key.state = SDL_RELEASED;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    event.key.keysym.sym = sym;
    (void)SDL_PushEvent(&event);
}

static void push_quit(void) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_QUIT;
    (void)SDL_PushEvent(&event);
}

static void push_resize(int width, int height) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_SIZE_CHANGED;
    event.window.data1 = width;
    event.window.data2 = height;
    (void)SDL_PushEvent(&event);
}

int32_t mapp_main(const mapp_api_t *api, int32_t argc, char **argv) {
    puts("APP_STARTED");
    fflush(stdout);
    REQUIRE(argc == 2);
    const uint32_t start = api->timer_millis();

    void *surface = api->gfx_create(160, 160);
    REQUIRE(surface != NULL);
    api->gfx_clear(surface, 4);
    api->gfx_fill_rect(surface, 8, 8, 64, 64, 15);
    api->gfx_present(surface, 80, 80);

    if (strcmp(argv[1], "interactive") == 0) {
        /* Without a key script the SDL viewer must not autoquit. */
        api->timer_sleep(400);
        REQUIRE(api->timer_millis() - start >= 300u);
        REQUIRE(api->keyboard_try_read() == -1);

        push_resize(640, 480);
        push_keyup(SDLK_a);
        push_key(SDLK_a, 0, 0);
        push_key(SDLK_b, KMOD_LSHIFT, 0);
        push_key(SDLK_c, KMOD_LCTRL, 0);
        push_key(SDLK_UP, 0, 0);
        push_key(SDLK_DOWN, 0, 0);
        push_key(SDLK_LEFT, 0, 0);
        push_key(SDLK_RIGHT, 0, 0);
        push_key(SDLK_ESCAPE, KMOD_LSHIFT, 0);
        push_key(SDLK_a, 0, 1);
        push_key(SDLK_RIGHTBRACKET, KMOD_LCTRL, 0);

        static const int32_t expected[] = {
            'a', 'B', 3, 0xB5, 0xB4, 0xB6, 0xB7, 3, 0x1D,
        };
        for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++)
            REQUIRE(api->keyboard_try_read() == expected[i]);
        REQUIRE(api->keyboard_try_read() == -1);

        push_quit();
        REQUIRE(api->keyboard_read() == 'q');
        REQUIRE(api->keyboard_try_read() == 'q');
        api->gfx_present(surface, 80, 80);
    } else if (strcmp(argv[1], "scripted") == 0) {
        /* Scripted input stays authoritative even while SDL events arrive. */
        push_key(SDLK_z, 0, 0);
        REQUIRE(api->keyboard_try_read() == 65);
        REQUIRE(api->keyboard_read() == 66);
        REQUIRE(api->keyboard_read() == 'q');
        REQUIRE(api->timer_millis() - start >= 250u);
        REQUIRE(api->keyboard_try_read() == 'q');
    } else if (strcmp(argv[1], "keyexit") == 0) {
        /* A cooperative app exits on ordinary interactive keys without close. */
        push_key(SDLK_x, 0, 0);
        push_key(SDLK_q, 0, 0);
        REQUIRE(api->keyboard_read() == 'x');
        REQUIRE(api->keyboard_read() == 'q');
    } else {
        REQUIRE(0);
    }

    api->gfx_destroy(surface);
    if (strcmp(argv[1], "interactive") == 0) puts("PASS_SDL_INTERACTIVE");
    else if (strcmp(argv[1], "scripted") == 0)
        puts("PASS_SDL_SCRIPT");
    else
        puts("PASS_SDL_KEYEXIT");
    return 0;
}
