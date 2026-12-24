/*
 * tools/sim/sdl_view.c — optional SDL2 graphical viewer and input backend.
 *
 * No firmware or ABI code links this module; the headless simulator build
 * never compiles it. It owns all SDL resources and input state privately and
 * uses the shared core/gfx.c row converter rather than duplicating palette or
 * surface logic. All window and keyboard work stays on the opening thread.
 */

#include "sdl_view.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

struct sim_viewer {
    SDL_Window *window;
    SDL_Renderer *renderer;
    SDL_Texture *texture;
    uint32_t *logical;
    SDL_threadID owner;
    int32_t keys[SIM_VIEW_KEY_QUEUE];
    unsigned key_head;
    unsigned key_count;
    bool has_frame;
    bool close_requested;
    bool failed;
    bool needs_redraw;
};

static bool _on_owner(const sim_viewer_t *viewer) {
    return viewer && SDL_ThreadID() == viewer->owner;
}

static void _clear_keys(sim_viewer_t *viewer) {
    viewer->key_head = 0;
    viewer->key_count = 0;
}

static void _queue_key(sim_viewer_t *viewer, int32_t key) {
    if (viewer->key_count == SIM_VIEW_KEY_QUEUE) return;
    unsigned tail = (viewer->key_head + viewer->key_count) % SIM_VIEW_KEY_QUEUE;
    viewer->keys[tail] = key;
    viewer->key_count++;
}

static void _request_close(sim_viewer_t *viewer) {
    if (!viewer || viewer->close_requested) return;
    viewer->close_requested = true;
    _clear_keys(viewer);
    if (viewer->window) SDL_HideWindow(viewer->window);
}

static void _fail(sim_viewer_t *viewer, const char *operation) {
    if (!viewer) return;
    if (!viewer->failed) fprintf(stderr, "sim: SDL %s failed: %s\n", operation, SDL_GetError());
    viewer->failed = true;
    _request_close(viewer);
}

static bool _us_shifted(uint32_t sym, uint32_t *out) {
    switch (sym) {
    case '1':
        *out = '!';
        return true;
    case '2':
        *out = '@';
        return true;
    case '3':
        *out = '#';
        return true;
    case '4':
        *out = '$';
        return true;
    case '5':
        *out = '%';
        return true;
    case '6':
        *out = '^';
        return true;
    case '7':
        *out = '&';
        return true;
    case '8':
        *out = '*';
        return true;
    case '9':
        *out = '(';
        return true;
    case '0':
        *out = ')';
        return true;
    case '-':
        *out = '_';
        return true;
    case '=':
        *out = '+';
        return true;
    case '[':
        *out = '{';
        return true;
    case ']':
        *out = '}';
        return true;
    case '\\':
        *out = '|';
        return true;
    case ';':
        *out = ':';
        return true;
    case '\'':
        *out = '"';
        return true;
    case ',':
        *out = '<';
        return true;
    case '.':
        *out = '>';
        return true;
    case '/':
        *out = '?';
        return true;
    case '`':
        *out = '~';
        return true;
    default:
        return false;
    }
}

int32_t sim_viewer_map_key(int32_t sdl_sym, uint16_t sdl_mod) {
    const uint32_t sym = (uint32_t)sdl_sym;
    const bool ctrl = (sdl_mod & KMOD_CTRL) != 0;
    const bool shift = (sdl_mod & KMOD_SHIFT) != 0;
    const bool caps = (sdl_mod & KMOD_CAPS) != 0;

    switch (sym) {
    case SDLK_ESCAPE:
        return shift ? SIM_KEY_BREAK : SIM_KEY_ESC;
    case SDLK_UP:
        return SIM_KEY_UP;
    case SDLK_DOWN:
        return SIM_KEY_DOWN;
    case SDLK_LEFT:
        return SIM_KEY_LEFT;
    case SDLK_RIGHT:
        return SIM_KEY_RIGHT;
    case SDLK_BACKSPACE:
        return SIM_KEY_BACKSPACE;
    case SDLK_TAB:
        return SIM_KEY_TAB;
    case SDLK_RETURN:
    case SDLK_KP_ENTER:
        return SIM_KEY_ENTER;
    default:
        break;
    }

    uint32_t code;
    if (sym >= 'a' && sym <= 'z') {
        code = (shift != caps) ? sym - 'a' + 'A' : sym;
    } else if (sym >= 'A' && sym <= 'Z') {
        code = sym;
    } else if (sym >= 0x20 && sym <= 0x7E) {
        code = sym;
        uint32_t shifted;
        if (shift && _us_shifted(sym, &shifted)) code = shifted;
    } else {
        return -1;
    }

    if (ctrl) {
        if (code >= 'A' && code <= 'Z') code = code - 'A' + 'a';
        if (code >= 'a' && code <= 'z') return (int32_t)(code - 'a' + 1);
        if (code == ']') return SIM_KEY_CTRL_CLOSE;
    }
    return (int32_t)code;
}

sim_view_rect_t sim_viewer_letterbox(int output_width, int output_height) {
    sim_view_rect_t rect = {0, 0, 0, 0};
    if (output_width <= 0 || output_height <= 0) return rect;
    int side = output_width < output_height ? output_width : output_height;
    rect.w = side;
    rect.h = side;
    rect.x = (output_width - side) / 2;
    rect.y = (output_height - side) / 2;
    return rect;
}

static bool _draw_frame(sim_viewer_t *viewer) {
    if (!_on_owner(viewer) || !viewer->renderer || !viewer->texture || viewer->failed ||
        viewer->close_requested)
        return false;

    int output_width = 0, output_height = 0;
    if (SDL_GetRendererOutputSize(viewer->renderer, &output_width, &output_height) != 0) {
        _fail(viewer, "GetRendererOutputSize");
        return false;
    }
    sim_view_rect_t dest = sim_viewer_letterbox(output_width, output_height);

    if (SDL_SetRenderDrawColor(viewer->renderer, 0, 0, 0, 255) != 0 ||
        SDL_RenderClear(viewer->renderer) != 0) {
        _fail(viewer, "RenderClear");
        return false;
    }

    bool copied = true;
    if (viewer->has_frame && dest.w > 0 && dest.h > 0) {
        SDL_Rect rect = {dest.x, dest.y, dest.w, dest.h};
        if (SDL_RenderCopy(viewer->renderer, viewer->texture, NULL, &rect) != 0) copied = false;
    }
    SDL_RenderPresent(viewer->renderer);
    if (!copied) {
        _fail(viewer, "RenderCopy");
        return false;
    }
    return true;
}

static bool _update_texture(sim_viewer_t *viewer) {
    if (SDL_UpdateTexture(viewer->texture, NULL, viewer->logical,
                          SIM_VIEW_DISPLAY * (int)sizeof(uint32_t)) != 0) {
        _fail(viewer, "UpdateTexture");
        return false;
    }
    return true;
}

sim_viewer_t *sim_viewer_open(const char *title, char *error, size_t error_capacity) {
    if (error && error_capacity) error[0] = '\0';
    if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0) {
        if (error && error_capacity) snprintf(error, error_capacity, "%s", SDL_GetError());
        return NULL;
    }

    sim_viewer_t *viewer = (sim_viewer_t *)calloc(1, sizeof *viewer);
    if (!viewer) {
        if (error && error_capacity) snprintf(error, error_capacity, "out of memory");
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        return NULL;
    }

    viewer->logical =
        (uint32_t *)malloc((size_t)SIM_VIEW_DISPLAY * SIM_VIEW_DISPLAY * sizeof(uint32_t));
    if (!viewer->logical) {
        if (error && error_capacity) snprintf(error, error_capacity, "out of memory");
        goto fail;
    }
    for (size_t i = 0; i < (size_t)SIM_VIEW_DISPLAY * SIM_VIEW_DISPLAY; i++)
        viewer->logical[i] = 0xFF000000u;

    viewer->window = SDL_CreateWindow(
        title ? title : "Satchel/OS simulator", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
        SIM_VIEW_DISPLAY, SIM_VIEW_DISPLAY, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIDDEN);
    if (!viewer->window) goto fail;

    viewer->renderer = SDL_CreateRenderer(viewer->window, -1, SDL_RENDERER_ACCELERATED);
    if (!viewer->renderer) viewer->renderer = SDL_CreateRenderer(viewer->window, -1, 0);
    if (!viewer->renderer) goto fail;

    viewer->texture =
        SDL_CreateTexture(viewer->renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING,
                          SIM_VIEW_DISPLAY, SIM_VIEW_DISPLAY);
    if (!viewer->texture) goto fail;

    viewer->owner = SDL_ThreadID();
    if (!_update_texture(viewer)) goto fail;
    if (SDL_SetRenderDrawColor(viewer->renderer, 0, 0, 0, 255) != 0 ||
        SDL_RenderClear(viewer->renderer) != 0)
        goto fail;
    SDL_RenderPresent(viewer->renderer);
    SDL_ShowWindow(viewer->window);
    return viewer;

fail:
    if (error && error_capacity && !error[0]) snprintf(error, error_capacity, "%s", SDL_GetError());
    if (viewer->texture) SDL_DestroyTexture(viewer->texture);
    if (viewer->renderer) SDL_DestroyRenderer(viewer->renderer);
    if (viewer->window) SDL_DestroyWindow(viewer->window);
    free(viewer->logical);
    free(viewer);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
    return NULL;
}

void sim_viewer_close(sim_viewer_t *viewer) {
    if (!viewer) return;
    if (SDL_ThreadID() != viewer->owner) {
        fprintf(stderr, "sim: SDL viewer must be closed on its owning thread\n");
        return;
    }
    SDL_FlushEvents(SDL_FIRSTEVENT, SDL_LASTEVENT);
    if (viewer->texture) SDL_DestroyTexture(viewer->texture);
    if (viewer->renderer) SDL_DestroyRenderer(viewer->renderer);
    if (viewer->window) SDL_DestroyWindow(viewer->window);
    free(viewer->logical);
    free(viewer);
    SDL_QuitSubSystem(SDL_INIT_VIDEO);
}

bool sim_viewer_poll(sim_viewer_t *viewer) {
    if (!_on_owner(viewer) || viewer->failed || viewer->close_requested) return false;

    for (unsigned processed = 0; processed < SIM_VIEW_EVENT_BUDGET; processed++) {
        SDL_Event event;
        if (!SDL_PollEvent(&event)) break;
        switch (event.type) {
        case SDL_QUIT:
            _request_close(viewer);
            break;
        case SDL_WINDOWEVENT:
            switch (event.window.event) {
            case SDL_WINDOWEVENT_CLOSE:
                _request_close(viewer);
                break;
            case SDL_WINDOWEVENT_SIZE_CHANGED:
            case SDL_WINDOWEVENT_RESIZED:
            case SDL_WINDOWEVENT_EXPOSED:
            case SDL_WINDOWEVENT_SHOWN:
                viewer->needs_redraw = true;
                break;
            default:
                break;
            }
            break;
        case SDL_KEYDOWN: {
            if (event.key.repeat) break;
            int32_t key =
                sim_viewer_map_key((int32_t)event.key.keysym.sym, (uint16_t)event.key.keysym.mod);
            if (key >= 0) _queue_key(viewer, key);
            break;
        }
        default:
            break;
        }
        if (viewer->close_requested) break;
    }

    if (viewer->close_requested) return false;
    if (viewer->needs_redraw) {
        viewer->needs_redraw = false;
        if (!_draw_frame(viewer)) return false;
    }
    return !viewer->failed;
}

bool sim_viewer_take_key(sim_viewer_t *viewer, int32_t *key) {
    if (!_on_owner(viewer) || !key || viewer->key_count == 0) return false;
    *key = viewer->keys[viewer->key_head];
    viewer->key_head = (viewer->key_head + 1) % SIM_VIEW_KEY_QUEUE;
    viewer->key_count--;
    return true;
}

bool sim_viewer_close_requested(const sim_viewer_t *viewer) {
    return viewer && viewer->close_requested;
}

bool sim_viewer_present(sim_viewer_t *viewer, const gfx_surface_t *surface, int32_t origin_x,
                        int32_t origin_y) {
    if (!_on_owner(viewer) || !surface || !surface->pixels || !surface->width || !surface->height ||
        viewer->failed || viewer->close_requested)
        return false;

    uint16_t rx = 0, ry = 0, rw = surface->width, rh = surface->height;
    if (surface->dirty_any && !gfx_dirty_bounds(surface, &rx, &ry, &rw, &rh)) return false;

    int64_t sx0 = rx, sy0 = ry;
    int64_t dx0 = (int64_t)origin_x + rx;
    int64_t dy0 = (int64_t)origin_y + ry;
    int64_t dx1 = dx0 + rw;
    int64_t dy1 = dy0 + rh;
    if (dx0 < 0) {
        sx0 -= dx0;
        dx0 = 0;
    }
    if (dy0 < 0) {
        sy0 -= dy0;
        dy0 = 0;
    }
    if (dx1 > SIM_VIEW_DISPLAY) dx1 = SIM_VIEW_DISPLAY;
    if (dy1 > SIM_VIEW_DISPLAY) dy1 = SIM_VIEW_DISPLAY;

    if (dx0 < dx1 && dy0 < dy1 && sx0 < surface->width && sy0 < surface->height) {
        uint8_t row[SIM_VIEW_DISPLAY * 3];
        int width = (int)(dx1 - dx0);
        for (int64_t y = dy0; y < dy1; y++) {
            int64_t sy = sy0 + (y - dy0);
            if (sy >= surface->height) break;
            size_t written =
                gfx_row_to_rgb888(surface, (uint16_t)sy, (uint16_t)sx0, (uint16_t)width, row);
            if (written == 0) continue;
            uint32_t *dest = viewer->logical + (size_t)y * SIM_VIEW_DISPLAY + (size_t)dx0;
            for (int x = 0; x < width; x++) {
                uint32_t r = row[x * 3 + 0];
                uint32_t g = row[x * 3 + 1];
                uint32_t b = row[x * 3 + 2];
                dest[x] = 0xFF000000u | (r << 16) | (g << 8) | b;
            }
        }
    }

    viewer->has_frame = true;
    if (!_update_texture(viewer)) return false;
    return _draw_frame(viewer);
}

bool sim_viewer_copy_panel(const sim_viewer_t *viewer, uint8_t *rgb888) {
    if (!_on_owner(viewer) || !rgb888) return false;
    for (size_t i = 0; i < (size_t)SIM_VIEW_DISPLAY * SIM_VIEW_DISPLAY; i++) {
        uint32_t pixel = viewer->logical[i];
        rgb888[i * 3 + 0] = (uint8_t)(pixel >> 16);
        rgb888[i * 3 + 1] = (uint8_t)(pixel >> 8);
        rgb888[i * 3 + 2] = (uint8_t)pixel;
    }
    return true;
}
