/*
 * test_lcd_text.c — text-cell backgrounds, scrolling, status row and cursor.
 */

#include "core/lcd_text.h"
#include "test_util.h"

#include <string.h>

#define FG1 0x123456u
#define BG1 0xABCDEFu
#define FG2 0x00FF00u
#define BG2 0xFF0000u
#define FGD 0x0A0B0Cu
#define BGD 0x0D0E0Fu

static const uint8_t GLYPH_A[16] = {0x80, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t GLYPH_B[16] = {0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0};

typedef struct {
    char seen[8];
    int count;
} glyph_log_t;

static const uint8_t *test_glyph(void *ctx, char ch) {
    glyph_log_t *log = (glyph_log_t *)ctx;
    if (log) {
        int index = log->count++;
        if (index < (int)sizeof log->seen) log->seen[index] = ch;
    }
    if (ch == 'A') return GLYPH_A;
    if (ch == 'B') return GLYPH_B;
    return NULL;
}

static void expect_pixel(const uint8_t *rgb, int x, uint8_t r, uint8_t g, uint8_t b) {
    CHECK_EQ(rgb[x * 3 + 0], r);
    CHECK_EQ(rgb[x * 3 + 1], g);
    CHECK_EQ(rgb[x * 3 + 2], b);
}

void test_lcd_text(void) {
    lcd_text_grid_t grid;
    memset(&grid, 0, sizeof grid);
    lcd_text_clear(&grid, LCD_ROWS, FGD, BGD);

    /* Reserved status row survives a terminal-only clear. */
    lcd_text_set(&grid, LCD_ROWS - 1, 0, 'S', FG1, BG1);
    lcd_text_set(&grid, 0, 0, 'X', FG2, BG2);
    lcd_text_clear(&grid, LCD_ROWS - 1, FGD, BGD);
    lcd_text_cell_t status, cleared;
    CHECK(lcd_text_get(&grid, LCD_ROWS - 1, 0, &status));
    CHECK_EQ(status.ch, 'S');
    CHECK_EQ(status.fg, FG1);
    CHECK_EQ(status.bg, BG1);
    CHECK(lcd_text_get(&grid, 0, 0, &cleared));
    CHECK_EQ(cleared.ch, ' ');
    CHECK_EQ(cleared.fg, FGD);
    CHECK_EQ(cleared.bg, BGD);
    CHECK(!lcd_text_get(&grid, -1, 0, &cleared));
    CHECK(!lcd_text_get(&grid, LCD_ROWS, 0, &cleared));
    CHECK(!lcd_text_get(&grid, 0, -1, &cleared));
    CHECK(!lcd_text_get(&grid, 0, LCD_COLS, &cleared));
    CHECK(!lcd_text_get(&grid, 0, 0, NULL));

    /* Scroll moves text, fg and bg together and leaves the status row alone. */
    lcd_text_clear(&grid, LCD_ROWS, FGD, BGD);
    lcd_text_set(&grid, 0, 0, 'A', FG1, BG1);
    lcd_text_set(&grid, 1, 0, 'B', FG2, BG2);
    lcd_text_set(&grid, LCD_ROWS - 2, LCD_COLS - 1, 'X', FG1, BG2);
    lcd_text_set(&grid, LCD_ROWS - 1, 0, 'S', FG1, BG1);
    lcd_text_scroll(&grid, LCD_ROWS - 1, FGD, BGD);

    lcd_text_cell_t moved, blank;
    CHECK(lcd_text_get(&grid, 0, 0, &moved));
    CHECK_EQ(moved.ch, 'B');
    CHECK_EQ(moved.fg, FG2);
    CHECK_EQ(moved.bg, BG2);
    CHECK(lcd_text_get(&grid, LCD_ROWS - 2, LCD_COLS - 1, &blank));
    CHECK_EQ(blank.ch, ' ');
    CHECK_EQ(blank.fg, FGD);
    CHECK_EQ(blank.bg, BGD);
    CHECK(lcd_text_get(&grid, LCD_ROWS - 1, 0, &status));
    CHECK_EQ(status.ch, 'S');
    CHECK_EQ(status.fg, FG1);
    CHECK_EQ(status.bg, BG1);

    /* Rendering a scrolled row uses the moved cell's own background, not a
       global clear colour, and the glyph bit order stays leftmost-first. */
    uint8_t rgb[LCD_WIDTH * 3];
    memset(rgb, 0, sizeof rgb);
    glyph_log_t log;
    memset(&log, 0, sizeof log);
    CHECK(lcd_text_render_scanline(&grid, 0, 0, rgb, test_glyph, &log));
    expect_pixel(rgb, 0, 0xFC, 0x00, 0x00); /* BG2 & 0xFC, not the clear colour */
    expect_pixel(rgb, 7, 0x00, 0xFC, 0x00); /* FG2, GLYPH_B bit 0 */
    CHECK_EQ(log.count, LCD_COLS);
    CHECK_EQ(log.seen[0], 'B');

    /* Per-cell fg/bg with panel masking, blank fallback and normalization. */
    lcd_text_clear(&grid, LCD_ROWS, FGD, BGD);
    lcd_text_set(&grid, 0, 0, 'A', FG1, BG1);
    lcd_text_set(&grid, 0, 1, 'B', FG2, BG2);
    lcd_text_set(&grid, 0, 2, 0x01, FG1, BG2);
    memset(rgb, 0, sizeof rgb);
    memset(&log, 0, sizeof log);
    CHECK(lcd_text_render_scanline(&grid, 0, 0, rgb, test_glyph, &log));
    expect_pixel(rgb, 0, 0x10, 0x34, 0x54);  /* FG1 & 0xFC, A bit 7 */
    expect_pixel(rgb, 1, 0xA8, 0xCC, 0xEC);  /* BG1 & 0xFC */
    expect_pixel(rgb, 8, 0xFC, 0x00, 0x00);  /* BG2 & 0xFC, B bit 0 off */
    expect_pixel(rgb, 15, 0x00, 0xFC, 0x00); /* FG2, B bit 0 on */
    expect_pixel(rgb, 16, 0xFC, 0x00, 0x00); /* invalid char normalized */
    expect_pixel(rgb, 23, 0xFC, 0x00, 0x00);
    CHECK_EQ(log.seen[2], ' ');
    expect_pixel(rgb, 24, 0x0C, 0x0C, 0x0C); /* BG cleared with BGD & 0xFC */

    CHECK(!lcd_text_render_scanline(&grid, -1, 0, rgb, test_glyph, NULL));
    CHECK(!lcd_text_render_scanline(&grid, LCD_ROWS, 0, rgb, test_glyph, NULL));
    CHECK(!lcd_text_render_scanline(&grid, 0, -1, rgb, test_glyph, NULL));
    CHECK(!lcd_text_render_scanline(&grid, 0, LCD_CHAR_H, rgb, test_glyph, NULL));
    CHECK(!lcd_text_render_scanline(&grid, 0, 0, NULL, test_glyph, NULL));
    CHECK(!lcd_text_render_scanline(&grid, 0, 0, rgb, NULL, NULL));
    CHECK(!lcd_text_render_scanline(NULL, 0, 0, rgb, test_glyph, NULL));

    /* Cursor overlay: block inverts the cell's own colours; hidden and
       underscore states restore/draw against the cell background. */
    lcd_text_clear(&grid, LCD_ROWS, FGD, BGD);
    lcd_text_set(&grid, 2, 3, 'A', FG1, BG1);
    char out_ch;
    uint32_t out_fg, out_bg;
    CHECK(lcd_text_cursor_cell(&grid, 3, 2, true, true, &out_ch, &out_fg, &out_bg));
    CHECK_EQ(out_ch, 'A');
    CHECK_EQ(out_fg, BG1);
    CHECK_EQ(out_bg, FG1);
    CHECK(lcd_text_cursor_cell(&grid, 3, 2, true, false, &out_ch, &out_fg, &out_bg));
    CHECK_EQ(out_ch, '_');
    CHECK_EQ(out_fg, FG1);
    CHECK_EQ(out_bg, BG1);
    CHECK(lcd_text_cursor_cell(&grid, 3, 2, false, true, &out_ch, &out_fg, &out_bg));
    CHECK_EQ(out_ch, 'A');
    CHECK_EQ(out_fg, FG1);
    CHECK_EQ(out_bg, BG1);

    lcd_text_set(&grid, LCD_ROWS - 1, 0, 'S', FG1, BG1);
    CHECK(lcd_text_cursor_cell(&grid, 0, LCD_ROWS - 1, false, true, &out_ch, &out_fg, &out_bg));
    CHECK_EQ(out_ch, 'S');
    CHECK_EQ(out_bg, BG1);
    CHECK(!lcd_text_cursor_cell(&grid, -1, 0, false, true, &out_ch, &out_fg, &out_bg));
    CHECK(!lcd_text_cursor_cell(&grid, LCD_COLS, 0, false, true, &out_ch, &out_fg, &out_bg));
    CHECK(!lcd_text_cursor_cell(&grid, 0, LCD_ROWS, false, true, &out_ch, &out_fg, &out_bg));
    CHECK(lcd_text_cursor_cell(&grid, 0, 0, false, true, NULL, NULL, NULL));
}
