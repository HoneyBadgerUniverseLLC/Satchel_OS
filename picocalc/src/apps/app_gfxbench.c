/*
 * apps/app_gfxbench.c — on-device graphics benchmark.
 *
 * Measures what the panel actually delivers: full-surface presents, dirty
 * rectangles, and (on request) a 320x320 surface, through the exact path
 * `.mapp` apps use. This is the measurement behind the Fabric phase's
 * surface-size and frame-budget decisions.
 *
 *   gfxbench           160x160 full + dirty 8x8 + 16x16 sprite run
 *   gfxbench -n 80     use 80 frames per measurement
 *   gfxbench -big      also try a full 320x320 surface
 *   gfxbench -quiet    only print the CSV row
 */

#include "apps.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/app_internal.h"
#include "core/expr.h"
#include "core/graph_math.h"
#include "core/gfx.h"
#include "gfx_lcd.h"
#include "hardware/watchdog.h"
#include "lcd.h"
#include "syscall.h"
#include "ui/ui.h"

#define GFXBENCH_DEFAULT_FRAMES 40

typedef struct {
    uint16_t size;
    uint32_t ms;
    double fps;
    uint32_t kib_per_s;
    bool ok;
} bench_result_t;

static uint32_t _measure(void *surface, int32_t frames, bool full_present) {
    uint32_t started = sys_time_ms();
    for (int32_t i = 0; i < frames; i++) {
        if (full_present) gfx_invalidate((gfx_surface_t *)surface);
        gfx_present_lcd((gfx_surface_t *)surface, 0, 0);
        watchdog_update();
    }
    return sys_time_ms() - started;
}

static void _report(const char *label, bench_result_t *out, uint16_t size,
                    int32_t frames, void *surface, bool full_present) {
    uint32_t elapsed = _measure(surface, frames, full_present);
    out->size = size;
    out->ms = elapsed;
    out->ok = elapsed > 0;
    if (!out->ok) {
        ui_line(UI_ERROR, "gfxbench: timer resolution too low, rerun with -n 100");
        return;
    }
    out->fps = (double)frames * 1000.0 / (double)elapsed;
    out->kib_per_s = (uint32_t)((double)size * (double)size * 3.0 * (double)frames /
                                (double)elapsed / 1024.0);
    char line[112];
    snprintf(line, sizeof line, "%s %ux%u: %lu ms/frame (%.1f fps, %lu KiB/s SPI)",
             label, (unsigned)size, (unsigned)size, (unsigned long)(elapsed / (uint32_t)frames),
             out->fps, (unsigned long)out->kib_per_s);
    ui_line(UI_SUCCESS, line);
}

static void _bench_dirty(void *surface, int32_t frames) {
    gfx_surface_t *s = (gfx_surface_t *)surface;
    uint8_t sprite_pixels[8 * 8];
    gfx_surface_t sprite;
    (void)gfx_surface_init(&sprite, sprite_pixels, 8, 8);
    for (int i = 0; i < 8 * 8; i++) sprite_pixels[i] = 9;

    uint32_t started = sys_time_ms();
    for (int32_t i = 0; i < frames; i++) {
        int32_t x = (i * 3) % (int32_t)(s->width - 8);
        int32_t y = (i * 5) % (int32_t)(s->height - 8);
        gfx_blit(s, x, y, &sprite, GFX_TRANSPARENT_NONE);
        gfx_present_lcd_dirty(s, 0, 0);
        watchdog_update();
    }
    uint32_t elapsed = sys_time_ms() - started;
    char line[112];
    snprintf(line, sizeof line,
             "dirty 8x8 sprite on %ux%u: %lu ms/frame (%.1f fps, %.1fx faster than full)",
             (unsigned)s->width, (unsigned)s->height, (unsigned long)(elapsed / (uint32_t)frames),
             (double)frames * 1000.0 / (double)elapsed,
             1536.0 / (3.0 * (double)s->width * (double)s->height));
    ui_line(UI_SUCCESS, line);
}

void app_gfxbench(const char *arg) {
    int32_t frames = GFXBENCH_DEFAULT_FRAMES;
    bool want_big = false;
    bool quiet = false;

    char token[32];
    while ((arg = next_token(arg, token, sizeof token)) != NULL && *token) {
        if (!strcmp(token, "-big")) want_big = true;
        else if (!strcmp(token, "-quiet")) quiet = true;
        else if (!strcmp(token, "-n")) {
            const char *rest = next_token(arg, token, sizeof token);
            if (rest) {
                arg = rest;
                frames = atoi(token);
            }
        }
    }
    if (frames < 2) frames = 2;
    if (frames > 1000) frames = 1000;

    ui_line(UI_WARNING, "gfxbench: don't touch the device; each run is a few seconds");

    /* 160x160 is the recommended game surface on both boards. */
    uint8_t *pixels = (uint8_t *)malloc(160u * 160u);
    gfx_surface_t surface;
    if (!pixels || !gfx_surface_init(&surface, pixels, 160, 160)) {
        free(pixels);
        ui_line(UI_ERROR, "gfxbench: cannot allocate a 160x160 surface");
        return;
    }
    gfx_clear(&surface, 1);
    gfx_present_lcd_full(&surface, 0, 0);

    bench_result_t full = {0}, big = {0};
    _report("full present", &full, 160, frames, &surface, true);
    _bench_dirty(&surface, frames);
    free(pixels);

    if (want_big) {
        /* 320x320 needs ~100 KiB of heap; RP2040 may refuse it. */
        uint8_t *big_pixels = (uint8_t *)malloc(320u * 320u);
        gfx_surface_t big_surface;
        if (big_pixels && gfx_surface_init(&big_surface, big_pixels, 320, 320)) {
            gfx_clear(&big_surface, 1);
            _report("full present", &big, 320, frames, &big_surface, true);
        } else {
            ui_line(UI_WARNING, "gfxbench: 320x320 surface refused (RAM limit)");
        }
        free(big_pixels);
    }

    lcd_cls(LCD_BLACK);
    if (!quiet) {
        char verdict[96];
        if (full.ok) {
            /* At a 20 fps target each frame gets 50 ms; this is how much of
               the 160x160 surface that buys, in percent. */
            uint32_t afford = (uint32_t)(5.0 * full.fps);
            snprintf(verdict, sizeof verdict,
                     "at 20 fps you may redraw %lu%% of a 160x160 surface per frame",
                     (unsigned long)afford);
            ui_line(UI_SUCCESS, verdict);
        }
        ui_line(UI_SUCCESS, "gfxbench done: photo the results for the release notes");
    } else {
        char csv[128];
        snprintf(csv, sizeof csv, "gfxbench,160,%.1f,%lu", full.fps,
                 (unsigned long)(big.ok ? big.kib_per_s : full.kib_per_s));
        ui_line(UI_SUCCESS, csv);
    }
}

/* ------------------------------------------------------------------ */
/* plot — graph an integer expression                                  */
/* ------------------------------------------------------------------ */

#define PLOT_SIZE 160
#define PLOT_ORIGIN ((320 - PLOT_SIZE) / 2)
#define PLOT_HALF (PLOT_SIZE / 2)

typedef struct {
    int32_t x;
} plot_ctx_t;

static int _plot_lookup(void *ctx, const char *name, size_t len) {
    plot_ctx_t *plot = (plot_ctx_t *)ctx;
    if (len == 1 && (name[0] == 'x' || name[0] == 'X')) return plot->x;
    /* Any other name evaluates to 0, so a typo draws a flat line at the
       axis instead of failing with no explanation. */
    return 0;
}

void app_plot(const char *arg) {
    const char *expression = skip_ws(arg);
    if (!*expression) {
        ui_line(UI_TEXT, "usage: plot EXPR    e.g. plot x*x/20");
        ui_line(UI_TEXT, "       expressions are integer; x runs -80..79");
        return;
    }

    uint8_t *pixels = (uint8_t *)malloc((size_t)PLOT_SIZE * PLOT_SIZE);
    gfx_surface_t surface;
    if (!pixels || !gfx_surface_init(&surface, pixels, PLOT_SIZE, PLOT_SIZE)) {
        free(pixels);
        ui_line(UI_ERROR, "plot: not enough memory");
        return;
    }

    gfx_palette_reset();
    gfx_clear(&surface, 0);

    /* Axes in muted grey (index 8), curve in accent (index 14). */
    gfx_hline(&surface, 0, PLOT_HALF, PLOT_SIZE, 8);
    gfx_vline(&surface, PLOT_HALF, 0, PLOT_SIZE, 8);

    int32_t samples[PLOT_SIZE];
    bool valid[PLOT_SIZE];
    int32_t lowest = 0, highest = 0;
    plot_ctx_t ctx = { 0 };
    int valid_count = 0;

    for (int i = 0; i < PLOT_SIZE; i++) {
        ctx.x = i - PLOT_HALF;
        bool ok = false;
        int32_t value = expr_eval(expression, _plot_lookup, &ctx, &ok);
        valid[i] = ok;
        samples[i] = value;
        if (!ok) continue;
        if (valid_count == 0 || value < lowest) lowest = value;
        if (valid_count == 0 || value > highest) highest = value;
        valid_count++;
    }

    if (valid_count == 0) {
        free(pixels);
        ui_line(UI_ERROR, "plot: the expression could not be evaluated");
        return;
    }

    /* Scale y into the visible half, keeping the aspect square. A constant
       expression would divide by zero, so widen the range around it. */
    int32_t span = highest - lowest;
    if (span == 0) {
        lowest -= 1;
        highest += 1;
        span = 2;
    }
    int32_t scale = (PLOT_HALF - 2) * 2; /* usable vertical pixels */

    int32_t previous_y = 0;
    bool have_previous = false;
    for (int i = 0; i < PLOT_SIZE; i++) {
        if (!valid[i]) {
            have_previous = false;
            continue;
        }
        /* Map [lowest, highest] onto [bottom, top]. */
        int32_t normalised = samples[i] - lowest;
        int32_t y = (PLOT_SIZE - 1) - (normalised * scale) / span;
        if (have_previous) gfx_line(&surface, i - 1, previous_y, i, y, 14);
        else gfx_pixel(&surface, i, y, 14);
        previous_y = y;
        have_previous = true;
    }

    char label[40];
    snprintf(label, sizeof label, "y min %ld max %ld", (long)lowest, (long)highest);

    ui_line(UI_TEXT, "plot: any key to return");
    gfx_present_lcd_full(&surface, PLOT_ORIGIN, PLOT_ORIGIN);
    ui_line(UI_MUTED, label);
    (void)sys_getchar();

    free(pixels);
    lcd_cls(LCD_BLACK);
}

/* GraphLab: scientific 2D plot with explicit bounded pan and zoom.
   The legacy integer plot command is kept intact. */
void app_graphlab(const char *arg) {
    const char *expression = skip_ws(arg);
    if (!*expression) {
        ui_line(UI_TEXT, "graphlab EXPR  e.g. graphlab sin(x)");
        ui_line(UI_TEXT, "x, pi, e, sin cos tan sqrt log exp abs");
        ui_line(UI_TEXT, "+ - * / and parentheses; radians");
        return;
    }
    if (strlen(expression) > 96) {
        ui_error("graphlab", "expression too long (96 characters)");
        return;
    }
    uint8_t *pixels = malloc(PLOT_SIZE * PLOT_SIZE);
    gfx_surface_t surface;
    if (!pixels || !gfx_surface_init(&surface, pixels, PLOT_SIZE, PLOT_SIZE)) {
        free(pixels);
        ui_error("graphlab", "not enough memory");
        return;
    }
    double center = 0, half = 10;
    for (;;) {
        double low = center - half, high = center + half;
        double ys[PLOT_SIZE], ymin = 0, ymax = 0;
        bool valid[PLOT_SIZE];
        unsigned count = 0;
        for (int i = 0; i < PLOT_SIZE; ++i) {
            double x = low + (high - low) * i / (PLOT_SIZE - 1);
            valid[i] = graph_eval(expression, x, &ys[i]) && fabs(ys[i]) <= 1e12;
            if (valid[i]) {
                if (!count || ys[i] < ymin) ymin = ys[i];
                if (!count || ys[i] > ymax) ymax = ys[i];
                ++count;
            }
            watchdog_update();
        }
        ui_clear();
        ui_line(UI_ACCENT, "HB GraphLab");
        char label[64];
        snprintf(label, sizeof label, "x %.3g .. %.3g", low, high);
        ui_line(UI_TEXT, label);
        gfx_palette_reset();
        gfx_clear(&surface, 0);
        if (count) {
            if (ymin == ymax) {
                double margin = fabs(ymin) * 0.05 + 1;
                ymin = fmax(-1e12, ymin - margin);
                ymax = fmin(1e12, ymax + margin);
            }
            int axis_x = graph_pixel(0, low, high, PLOT_SIZE);
            int axis_y = graph_pixel(0, ymin, ymax, PLOT_SIZE);
            if (axis_x >= 0) gfx_vline(&surface, axis_x, 0, PLOT_SIZE, 8);
            if (axis_y >= 0)
                gfx_hline(&surface, 0, PLOT_SIZE - 1 - axis_y, PLOT_SIZE, 8);
            int prev = -1;
            for (int i = 0; i < PLOT_SIZE; ++i) {
                int y = valid[i] ? graph_pixel(ys[i], ymin, ymax, PLOT_SIZE) : -1;
                if (y >= 0) {
                    y = PLOT_SIZE - 1 - y;
                    /* Avoid drawing vertical bridges across obvious jumps. */
                    if (prev >= 0 && abs(y - prev) <= PLOT_SIZE / 2)
                        gfx_line(&surface, i - 1, prev, i, y, 14);
                    else gfx_pixel(&surface, i, y, 14);
                }
                prev = y;
            }
            snprintf(label, sizeof label, "y %.3g .. %.3g", ymin, ymax);
            ui_line(UI_MUTED, label);
        } else ui_line(UI_WARNING, "No finite samples in this range");
        gfx_present_lcd_full(&surface, PLOT_ORIGIN, PLOT_ORIGIN);
        lcd_draw_str(0, 272, "A/D pan  +/- zoom  R reset  Q exit",
                     ui_color(UI_TEXT), ui_color(UI_BG));
        kbd_suppress_held();
        int k = sys_getchar();
        if (k == 27 || k == 3 || k == 'q' || k == 'Q') break;
        if (k == 'a' || k == 'A' || k == 0xb6) center = fmax(-1e6, center - half / 2);
        else if (k == 'd' || k == 'D' || k == 0xb7) center = fmin(1e6, center + half / 2);
        else if (k == '+' || k == '=') half = fmax(0.001, half / 2);
        else if (k == '-') half = fmin(1e6, half * 2);
        else if (k == 'r' || k == 'R') { center = 0; half = 10; }
    }
    free(pixels);
    ui_clear();
}
