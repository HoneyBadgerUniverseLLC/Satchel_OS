/*
 * tools/sim/sdl_view.h — optional SDL2 window and keyboard backend.
 *
 * The dependency-free headless simulator never links this module. When the
 * simulator Makefile is invoked with SDL=1, runtime.c opens one viewer on the
 * application's thread and forwards presented gfx surfaces and keyboard reads
 * through it.
 */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/gfx.h"

/* Logical PicoCalc panel size, and bounds for per-poll work and input. */
#define SIM_VIEW_DISPLAY 320
#define SIM_VIEW_EVENT_BUDGET 64u
#define SIM_VIEW_KEY_QUEUE 64u

/*
 * Satchel/OS key ABI values mirrored from the firmware keyboard path:
 *   - printable ASCII 0x20..0x7E from core/kbd_core.c (_decode);
 *   - Ctrl+A..Z -> 1..26 and Ctrl+] -> 0x1D from core/kbd_core.c;
 *   - Esc -> 27 and Break (Shift+Esc) -> 3 for kbd_getc(), the non-terminal
 *     path in kbd.c/core/kbd_core.c;
 *   - Up 0xB5, Down 0xB4, Left 0xB6, Right 0xB7 from main.c and syscall.h
 *     (the historical OS ABI; kbd_core swaps physical Left/Down to match).
 */
#define SIM_KEY_BREAK 3
#define SIM_KEY_BACKSPACE 8
#define SIM_KEY_TAB 9
#define SIM_KEY_ENTER 13
#define SIM_KEY_ESC 27
#define SIM_KEY_CTRL_CLOSE 0x1D
#define SIM_KEY_UP 0xB5
#define SIM_KEY_DOWN 0xB4
#define SIM_KEY_LEFT 0xB6
#define SIM_KEY_RIGHT 0xB7

typedef struct sim_viewer sim_viewer_t;

typedef struct {
    int x;
    int y;
    int w;
    int h;
} sim_view_rect_t;

/*
 * Open a hidden 320x320 resizable window, renderer and streaming texture on
 * the calling thread. The window is only shown after every resource has been
 * created, so a failed initialization leaves no visible or stale surface.
 * Returns NULL with a message in error (when provided) on failure.
 */
sim_viewer_t *sim_viewer_open(const char *title, char *error, size_t error_capacity);

/*
 * Release the texture, renderer, window and video subsystem reference.
 * Must run on the same thread that called sim_viewer_open().
 */
void sim_viewer_close(sim_viewer_t *viewer);

/*
 * Drain at most SIM_VIEW_EVENT_BUDGET SDL events, queue mapped key presses in
 * arrival order (bounded by SIM_VIEW_KEY_QUEUE), repaint after resize/expose
 * and process window-close/quit requests. Returns false on close or failure.
 */
bool sim_viewer_poll(sim_viewer_t *viewer);

/* Consume the next queued Satchel key code without blocking. */
bool sim_viewer_take_key(sim_viewer_t *viewer, int32_t *key);

bool sim_viewer_close_requested(const sim_viewer_t *viewer);

/*
 * Present an indexed surface at (origin_x, origin_y) inside the 320x320
 * logical panel, then scale and letterbox that panel into the window.
 * The surface's gfx dirty rectangle is honored when dirty, matching the
 * firmware panel bridge; a clean surface presents in full.
 */
bool sim_viewer_present(sim_viewer_t *viewer, const gfx_surface_t *surface, int32_t origin_x,
                        int32_t origin_y);

/*
 * Copy the composed 320x320 logical panel as packed R,G,B bytes (307200
 * bytes) for rendering verification. Does not alter the frame.
 */
bool sim_viewer_copy_panel(const sim_viewer_t *viewer, uint8_t *rgb888);

/*
 * Map one SDL key symbol/modifier pair to a Satchel key code, or -1 when the
 * key has no Satchel ABI meaning.
 */
int32_t sim_viewer_map_key(int32_t sdl_sym, uint16_t sdl_mod);

/*
 * Fit the square logical display into an output rectangle, preserving its
 * aspect ratio and centering it with letterbox bars.
 */
sim_view_rect_t sim_viewer_letterbox(int output_width, int output_height);
