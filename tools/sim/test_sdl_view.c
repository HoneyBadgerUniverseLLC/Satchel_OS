/* Independent host SDL viewer contract probe; not a firmware app. */
#include "sdl_view.h"

#include <SDL.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CHECK(test)                                                                                \
    do {                                                                                           \
        if (!(test)) {                                                                             \
            fprintf(stderr, "assertion failed: %s (line %d)\n", #test, __LINE__);                  \
            return 1;                                                                              \
        }                                                                                          \
    } while (0)

static uint8_t _pixels[160 * 160];
static gfx_surface_t _surface;
static uint8_t _bg_pixels[320 * 320];
static uint8_t _sprite_pixels[16 * 16];
static uint8_t _panel[SIM_VIEW_DISPLAY * SIM_VIEW_DISPLAY * 3];

static void prepare_surface(void) {
    gfx_palette_reset();
    gfx_palette_set(1, 255, 0, 0);
    gfx_palette_set(2, 0, 255, 0);
    gfx_palette_set(3, 0, 0, 255);
    gfx_palette_set(4, 255, 255, 0);
    gfx_palette_set(5, 255, 0, 255);
    (void)gfx_surface_init(&_surface, _pixels, 160, 160);
    gfx_clear(&_surface, 0);
    gfx_fill_rect(&_surface, 0, 0, 80, 80, 1);
    gfx_fill_rect(&_surface, 80, 0, 80, 80, 2);
    gfx_fill_rect(&_surface, 0, 80, 160, 80, 3);
}

static int refresh_panel(sim_viewer_t *viewer) {
    CHECK(sim_viewer_copy_panel(viewer, _panel));
    return 0;
}

static int expect_pixel(int x, int y, uint8_t r, uint8_t g, uint8_t b) {
    size_t offset = ((size_t)y * SIM_VIEW_DISPLAY + (size_t)x) * 3u;
    if (_panel[offset] != r || _panel[offset + 1] != g || _panel[offset + 2] != b) {
        fprintf(stderr, "pixel (%d,%d) = %u,%u,%u expected %u,%u,%u\n", x, y, _panel[offset],
                _panel[offset + 1], _panel[offset + 2], r, g, b);
        return 1;
    }
    return 0;
}

static int test_rendering(sim_viewer_t *viewer) {
    gfx_palette_reset();
    gfx_palette_set(1, 255, 0, 0);
    gfx_palette_set(2, 0, 255, 0);
    gfx_palette_set(3, 0, 0, 255);
    gfx_palette_set(4, 255, 255, 0);
    gfx_palette_set(5, 255, 0, 255);

    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(0, 0, 0, 0, 0) == 0);
    CHECK(expect_pixel(319, 319, 0, 0, 0) == 0);

    gfx_surface_t background;
    CHECK(gfx_surface_init(&background, _bg_pixels, 320, 320));
    gfx_clear(&background, 2);
    CHECK(sim_viewer_present(viewer, &background, 0, 0));
    gfx_dirty_reset(&background);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(0, 0, 0, 255, 0) == 0);
    CHECK(expect_pixel(319, 319, 0, 255, 0) == 0);

    gfx_surface_t crop;
    CHECK(gfx_surface_init(&crop, _sprite_pixels, 16, 16));
    gfx_clear(&crop, 1);
    CHECK(sim_viewer_present(viewer, &crop, 10, 20));
    gfx_dirty_reset(&crop);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(10, 20, 255, 0, 0) == 0);
    CHECK(expect_pixel(25, 35, 255, 0, 0) == 0);
    CHECK(expect_pixel(9, 20, 0, 255, 0) == 0);
    CHECK(expect_pixel(26, 35, 0, 255, 0) == 0);
    CHECK(expect_pixel(319, 319, 0, 255, 0) == 0);

    /* A dirty one-pixel update must leave the overlay and rest of panel alone. */
    gfx_pixel(&background, 100, 100, 3);
    CHECK(sim_viewer_present(viewer, &background, 0, 0));
    gfx_dirty_reset(&background);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(100, 100, 0, 0, 255) == 0);
    CHECK(expect_pixel(101, 100, 0, 255, 0) == 0);
    CHECK(expect_pixel(50, 50, 0, 255, 0) == 0);
    CHECK(expect_pixel(10, 20, 255, 0, 0) == 0);

    /* Clipping at the top-left keeps the source offset correct. */
    gfx_clear(&crop, 2);
    gfx_pixel(&crop, 5, 5, 4);
    CHECK(sim_viewer_present(viewer, &crop, -5, -5));
    gfx_dirty_reset(&crop);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(0, 0, 255, 255, 0) == 0);
    CHECK(expect_pixel(1, 1, 0, 255, 0) == 0);
    CHECK(expect_pixel(10, 10, 0, 255, 0) == 0);
    CHECK(expect_pixel(10, 20, 255, 0, 0) == 0);
    CHECK(expect_pixel(100, 100, 0, 0, 255) == 0);

    /* Clipping at the bottom-right drops source pixels outside the panel. */
    gfx_clear(&crop, 2);
    gfx_pixel(&crop, 9, 9, 4);
    gfx_pixel(&crop, 10, 10, 5);
    CHECK(sim_viewer_present(viewer, &crop, 310, 310));
    gfx_dirty_reset(&crop);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(310, 310, 0, 255, 0) == 0);
    CHECK(expect_pixel(319, 319, 255, 255, 0) == 0);
    CHECK(expect_pixel(100, 100, 0, 0, 255) == 0);

    gfx_invalidate(&crop);
    CHECK(sim_viewer_present(viewer, &crop, INT32_MIN, INT32_MIN));
    gfx_dirty_reset(&crop);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(0, 0, 255, 255, 0) == 0);
    CHECK(expect_pixel(100, 100, 0, 0, 255) == 0);

    /* Palette invalidation and clean surfaces present in full. */
    gfx_palette_set(2, 10, 20, 30);
    gfx_invalidate(&background);
    CHECK(sim_viewer_present(viewer, &background, 0, 0));
    gfx_dirty_reset(&background);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(0, 0, 10, 20, 30) == 0);
    CHECK(expect_pixel(319, 319, 10, 20, 30) == 0);
    CHECK(expect_pixel(10, 20, 10, 20, 30) == 0);

    _bg_pixels[0] = 1;
    gfx_dirty_reset(&background);
    CHECK(sim_viewer_present(viewer, &background, 0, 0));
    gfx_dirty_reset(&background);
    CHECK(refresh_panel(viewer) == 0);
    CHECK(expect_pixel(0, 0, 255, 0, 0) == 0);
    CHECK(expect_pixel(319, 319, 10, 20, 30) == 0);
    return 0;
}

static int push_key(SDL_Keycode sym, Uint16 mod, Uint8 repeat) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_KEYDOWN;
    event.key.type = SDL_KEYDOWN;
    event.key.state = SDL_PRESSED;
    event.key.repeat = repeat;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    event.key.keysym.sym = sym;
    event.key.keysym.mod = mod;
    return SDL_PushEvent(&event);
}

static int push_keyup(SDL_Keycode sym) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_KEYUP;
    event.key.type = SDL_KEYUP;
    event.key.state = SDL_RELEASED;
    event.key.keysym.scancode = SDL_GetScancodeFromKey(sym);
    event.key.keysym.sym = sym;
    return SDL_PushEvent(&event);
}

static int push_quit(void) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_QUIT;
    return SDL_PushEvent(&event);
}

static int push_window_close(void) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_CLOSE;
    return SDL_PushEvent(&event);
}

static int push_resize(int width, int height) {
    SDL_Event event;
    memset(&event, 0, sizeof event);
    event.type = SDL_WINDOWEVENT;
    event.window.event = SDL_WINDOWEVENT_SIZE_CHANGED;
    event.window.data1 = width;
    event.window.data2 = height;
    return SDL_PushEvent(&event);
}

static void drain_sdl_queue(void) {
    SDL_Event event;
    while (SDL_PollEvent(&event)) {
    }
}

static int test_mapping(void) {
    CHECK(sim_viewer_map_key(SDLK_a, 0) == 'a');
    CHECK(sim_viewer_map_key(SDLK_a, KMOD_LSHIFT) == 'A');
    CHECK(sim_viewer_map_key(SDLK_a, KMOD_CAPS) == 'A');
    CHECK(sim_viewer_map_key(SDLK_a, KMOD_LSHIFT | KMOD_CAPS) == 'a');
    CHECK(sim_viewer_map_key('A', 0) == 'A');
    CHECK(sim_viewer_map_key(SDLK_1, 0) == '1');
    CHECK(sim_viewer_map_key(SDLK_1, KMOD_LSHIFT) == '!');
    CHECK(sim_viewer_map_key(SDLK_SLASH, KMOD_LSHIFT) == '?');
    CHECK(sim_viewer_map_key(SDLK_a, KMOD_LCTRL) == 1);
    CHECK(sim_viewer_map_key(SDLK_z, KMOD_LCTRL) == 26);
    CHECK(sim_viewer_map_key('A', KMOD_LCTRL | KMOD_LSHIFT) == 1);
    CHECK(sim_viewer_map_key(SDLK_RIGHTBRACKET, KMOD_LCTRL) == SIM_KEY_CTRL_CLOSE);
    CHECK(sim_viewer_map_key(SDLK_RIGHTBRACKET, KMOD_LCTRL | KMOD_LSHIFT) == '}');
    CHECK(sim_viewer_map_key(SDLK_ESCAPE, 0) == SIM_KEY_ESC);
    CHECK(sim_viewer_map_key(SDLK_ESCAPE, KMOD_LSHIFT) == SIM_KEY_BREAK);
    CHECK(sim_viewer_map_key(SDLK_UP, 0) == SIM_KEY_UP);
    CHECK(sim_viewer_map_key(SDLK_DOWN, 0) == SIM_KEY_DOWN);
    CHECK(sim_viewer_map_key(SDLK_LEFT, 0) == SIM_KEY_LEFT);
    CHECK(sim_viewer_map_key(SDLK_RIGHT, 0) == SIM_KEY_RIGHT);
    CHECK(sim_viewer_map_key(SDLK_BACKSPACE, 0) == SIM_KEY_BACKSPACE);
    CHECK(sim_viewer_map_key(SDLK_TAB, 0) == SIM_KEY_TAB);
    CHECK(sim_viewer_map_key(SDLK_RETURN, 0) == SIM_KEY_ENTER);
    CHECK(sim_viewer_map_key(SDLK_DELETE, 0) == -1);
    CHECK(sim_viewer_map_key(SDLK_F1, 0) == -1);
    CHECK(sim_viewer_map_key(SDLK_LSHIFT, 0) == -1);
    CHECK(sim_viewer_map_key(0x01000000, 0) == -1);
    return 0;
}

static int test_letterbox(void) {
    sim_view_rect_t r = sim_viewer_letterbox(320, 320);
    CHECK(r.x == 0 && r.y == 0 && r.w == 320 && r.h == 320);
    r = sim_viewer_letterbox(640, 480);
    CHECK(r.x == 80 && r.y == 0 && r.w == 480 && r.h == 480);
    r = sim_viewer_letterbox(100, 200);
    CHECK(r.x == 0 && r.y == 50 && r.w == 100 && r.h == 100);
    r = sim_viewer_letterbox(0, 200);
    CHECK(r.x == 0 && r.y == 0 && r.w == 0 && r.h == 0);
    r = sim_viewer_letterbox(200, -1);
    CHECK(r.x == 0 && r.y == 0 && r.w == 0 && r.h == 0);
    return 0;
}

static int run_gui_smoke(void) {
    char error[256];
    sim_viewer_t *viewer = sim_viewer_open("SDL GUI smoke", error, sizeof error);
    CHECK(viewer != NULL);
    const char *driver = SDL_GetCurrentVideoDriver();
    printf("GUI_DRIVER=%s\n", driver ? driver : "(none)");
    fflush(stdout);
    prepare_surface();
    CHECK(sim_viewer_present(viewer, &_surface, 80, 80));
    for (int i = 0; i < 5; i++) {
        CHECK(sim_viewer_poll(viewer));
        SDL_Delay(50);
    }
    CHECK(push_quit() == 1);
    CHECK(!sim_viewer_poll(viewer));
    CHECK(sim_viewer_close_requested(viewer));
    sim_viewer_close(viewer);
    puts("PASS_GUI");
    return 0;
}

typedef struct {
    sim_viewer_t *viewer;
    int present_result;
    int poll_result;
    int take_result;
    int copy_result;
} thread_probe_t;

static void *wrong_thread_present(void *arg) {
    thread_probe_t *probe = (thread_probe_t *)arg;
    int32_t key = 0;
    probe->present_result = sim_viewer_present(probe->viewer, &_surface, 80, 80) ? 1 : 0;
    probe->poll_result = sim_viewer_poll(probe->viewer) ? 1 : 0;
    probe->take_result = sim_viewer_take_key(probe->viewer, &key) ? 1 : 0;
    probe->copy_result = sim_viewer_copy_panel(probe->viewer, _panel) ? 1 : 0;
    return NULL;
}

int main(int argc, char **argv) {
    const char *mode = argc > 1 ? argv[1] : "dummy";

    if (strcmp(mode, "missing") == 0) {
        char error[256] = "";
        sim_viewer_t *viewer = sim_viewer_open("Missing display", error, sizeof error);
        if (viewer) {
            sim_viewer_close(viewer);
            fprintf(stderr, "expected SDL viewer initialization to fail\n");
            return 1;
        }
        CHECK(error[0] != '\0');
        CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
        puts("PASS_MISSING");
        return 0;
    }
    if (strcmp(mode, "gui") == 0) return run_gui_smoke();

    CHECK(test_mapping() == 0);
    CHECK(test_letterbox() == 0);
    CHECK(!sim_viewer_poll(NULL));
    CHECK(!sim_viewer_present(NULL, &_surface, 0, 0));
    CHECK(!sim_viewer_take_key(NULL, NULL));
    CHECK(!sim_viewer_copy_panel(NULL, _panel));
    CHECK(!sim_viewer_close_requested(NULL));
    sim_viewer_close(NULL);

    prepare_surface();
    char error[256];
    sim_viewer_t *viewer = sim_viewer_open("SDL viewer probe", error, sizeof error);
    CHECK(viewer != NULL);
    const char *driver = SDL_GetCurrentVideoDriver();
    CHECK(driver != NULL && strcmp(driver, "dummy") == 0);

    drain_sdl_queue();
    CHECK(push_resize(640, 480) == 1);
    CHECK(push_resize(0, 0) == 1);
    CHECK(sim_viewer_poll(viewer));
    CHECK(test_rendering(viewer) == 0);

    prepare_surface();
    CHECK(sim_viewer_present(viewer, &_surface, 80, 80));
    CHECK(sim_viewer_present(viewer, &_surface, -40, -40));
    CHECK(sim_viewer_present(viewer, &_surface, 300, 300));
    CHECK(!sim_viewer_present(viewer, NULL, 0, 0));
    CHECK(push_resize(640, 480) == 1);
    CHECK(sim_viewer_poll(viewer));

    thread_probe_t probe = {viewer, -1, -1, -1, -1};
    pthread_t thread;
    CHECK(pthread_create(&thread, NULL, wrong_thread_present, &probe) == 0);
    CHECK(pthread_join(thread, NULL) == 0);
    CHECK(probe.present_result == 0);
    CHECK(probe.poll_result == 0);
    CHECK(probe.take_result == 0);
    CHECK(probe.copy_result == 0);
    CHECK(sim_viewer_present(viewer, &_surface, 80, 80));

    drain_sdl_queue();
    CHECK(push_keyup(SDLK_a) == 1);
    CHECK(push_key(SDLK_a, 0, 0) == 1);
    CHECK(push_key(SDLK_b, KMOD_LSHIFT, 0) == 1);
    CHECK(push_key(SDLK_a, KMOD_LCTRL, 0) == 1);
    CHECK(push_key(SDLK_z, KMOD_LCTRL | KMOD_LSHIFT, 0) == 1);
    CHECK(push_key(SDLK_a, 0, 1) == 1);
    CHECK(push_key(SDLK_F1, 0, 0) == 1);
    CHECK(push_key(SDLK_ESCAPE, KMOD_LSHIFT, 0) == 1);
    CHECK(push_key(SDLK_ESCAPE, 0, 0) == 1);
    CHECK(push_key(SDLK_UP, 0, 0) == 1);
    CHECK(push_key(SDLK_DOWN, 0, 0) == 1);
    CHECK(push_key(SDLK_LEFT, 0, 0) == 1);
    CHECK(push_key(SDLK_RIGHT, 0, 0) == 1);
    CHECK(push_key(SDLK_RIGHTBRACKET, KMOD_LCTRL, 0) == 1);
    CHECK(push_key(SDLK_BACKSPACE, 0, 0) == 1);
    CHECK(push_key(SDLK_TAB, 0, 0) == 1);
    CHECK(push_key(SDLK_RETURN, 0, 0) == 1);
    CHECK(push_key(SDLK_DELETE, 0, 0) == 1);
    CHECK(push_key(SDLK_1, KMOD_LSHIFT, 0) == 1);
    CHECK(sim_viewer_poll(viewer));

    static const int32_t expected[] = {
        'a',
        'B',
        1,
        26,
        SIM_KEY_BREAK,
        SIM_KEY_ESC,
        SIM_KEY_UP,
        SIM_KEY_DOWN,
        SIM_KEY_LEFT,
        SIM_KEY_RIGHT,
        SIM_KEY_CTRL_CLOSE,
        SIM_KEY_BACKSPACE,
        SIM_KEY_TAB,
        SIM_KEY_ENTER,
        '!',
    };
    for (size_t i = 0; i < sizeof expected / sizeof expected[0]; i++) {
        int32_t key = -1;
        CHECK(sim_viewer_take_key(viewer, &key));
        CHECK(key == expected[i]);
    }
    int32_t key = -1;
    CHECK(!sim_viewer_take_key(viewer, &key));

    drain_sdl_queue();
    for (int i = 0; i < 80; i++)
        CHECK(push_key((SDL_Keycode)('a' + (i % 26)), 0, 0) == 1);
    CHECK(sim_viewer_poll(viewer));
    for (int i = 0; i < 64; i++) {
        CHECK(sim_viewer_take_key(viewer, &key));
        CHECK(key == 'a' + (i % 26));
    }
    CHECK(!sim_viewer_take_key(viewer, &key));
    CHECK(sim_viewer_poll(viewer));
    for (int i = 64; i < 80; i++) {
        CHECK(sim_viewer_take_key(viewer, &key));
        CHECK(key == 'a' + (i % 26));
    }
    CHECK(!sim_viewer_take_key(viewer, &key));

    for (int i = 0; i < 80; i++)
        CHECK(push_key((SDL_Keycode)('a' + (i % 26)), 0, 0) == 1);
    CHECK(sim_viewer_poll(viewer));
    CHECK(sim_viewer_poll(viewer));
    for (int i = 0; i < 64; i++) {
        CHECK(sim_viewer_take_key(viewer, &key));
        CHECK(key == 'a' + (i % 26));
    }
    CHECK(!sim_viewer_take_key(viewer, &key));
    drain_sdl_queue();

    CHECK(push_key(SDLK_x, 0, 0) == 1);
    CHECK(push_quit() == 1);
    CHECK(!sim_viewer_poll(viewer));
    CHECK(sim_viewer_close_requested(viewer));
    CHECK(!sim_viewer_take_key(viewer, &key));
    CHECK(!sim_viewer_present(viewer, &_surface, 80, 80));
    CHECK(!sim_viewer_poll(viewer));
    sim_viewer_close(viewer);
    CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);

    for (int i = 0; i < 8; i++) {
        viewer = sim_viewer_open("SDL cycle", error, sizeof error);
        CHECK(viewer != NULL);
        CHECK(sim_viewer_present(viewer, &_surface, 80, 80));
        drain_sdl_queue();
        CHECK(push_key(SDLK_q, 0, 0) == 1);
        CHECK(sim_viewer_poll(viewer));
        CHECK(sim_viewer_take_key(viewer, &key));
        CHECK(key == 'q');
        CHECK((i % 2 ? push_window_close() : push_quit()) == 1);
        CHECK(!sim_viewer_poll(viewer));
        CHECK(sim_viewer_close_requested(viewer));
        sim_viewer_close(viewer);
        CHECK(SDL_WasInit(SDL_INIT_VIDEO) == 0);
    }

    puts("PASS_SDL_VIEW");
    return 0;
}
