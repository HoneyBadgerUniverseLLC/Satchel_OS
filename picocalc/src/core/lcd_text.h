#pragma once
/*
 * core/lcd_text.h — portable text-cell grid, cursor overlay and row rendering.
 *
 * lcd.c owns the panel transport and the built-in font. This module owns the
 * hardware-independent text-cell state so host tests can verify per-cell
 * backgrounds, scrolling, reserved status row handling and cursor overlays.
 */

#include <stdbool.h>
#include <stdint.h>

#include "lcd.h"

typedef struct {
    char ch;
    uint32_t fg;
    uint32_t bg;
} lcd_text_cell_t;

typedef struct {
    char ch[LCD_ROWS][LCD_COLS];
    uint32_t fg[LCD_ROWS][LCD_COLS];
    uint32_t bg[LCD_ROWS][LCD_COLS];
} lcd_text_grid_t;

/* Normalize a stored text-cell character the way cell rendering does. */
char lcd_text_normalize(char ch);

/* Clear rows [0, rows) with fg/bg; rows outside the range are untouched. */
void lcd_text_clear(lcd_text_grid_t *grid, int rows, uint32_t fg, uint32_t bg);

/* Scroll rows [0, rows) up by one, blanking the last terminal row. */
void lcd_text_scroll(lcd_text_grid_t *grid, int rows, uint32_t fg, uint32_t bg);

/* Store one cell; out-of-range coordinates are ignored. */
void lcd_text_set(lcd_text_grid_t *grid, int row, int col, char ch, uint32_t fg, uint32_t bg);

/* Read one cell into `out`; returns false when out of range. */
bool lcd_text_get(const lcd_text_grid_t *grid, int row, int col, lcd_text_cell_t *out);

typedef const uint8_t *(*lcd_text_glyph_fn)(void *ctx, char ch);

/*
 * Compose one physical pixel row (LCD_WIDTH * 3 RGB bytes) for text row
 * `row`, glyph row `glyph_row` (0..LCD_CHAR_H-1). Each cell uses its own
 * stored fg/bg, masked like the panel driver (& 0xFC). Missing glyphs draw
 * the space glyph. Returns false for invalid row/glyph_row or a NULL callback.
 */
bool lcd_text_render_scanline(const lcd_text_grid_t *grid, int row, int glyph_row, uint8_t *rgb,
                              lcd_text_glyph_fn glyph, void *ctx);

/*
 * Compute the character and colours to draw for the terminal cursor at
 * (col, row). `visible` selects the overlay; hidden or erased cursors
 * restore the stored cell exactly. Returns false when out of range.
 */
bool lcd_text_cursor_cell(const lcd_text_grid_t *grid, int col, int row, bool visible, bool block,
                          char *ch, uint32_t *fg, uint32_t *bg);
