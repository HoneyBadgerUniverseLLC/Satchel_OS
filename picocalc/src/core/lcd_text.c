/*
 * core/lcd_text.c — portable text-cell grid, cursor overlay and row rendering.
 */

#include "core/lcd_text.h"

#include <string.h>

static const uint8_t _blank_glyph[LCD_CHAR_H] = {0};

char lcd_text_normalize(char ch) {
    unsigned char c = (unsigned char)ch;
    if (c < 0x20 || c > 0x7E) return ' ';
    return (char)c;
}

void lcd_text_clear(lcd_text_grid_t *grid, int rows, uint32_t fg, uint32_t bg) {
    if (!grid) return;
    if (rows < 0) rows = 0;
    if (rows > LCD_ROWS) rows = LCD_ROWS;
    for (int r = 0; r < rows; r++) {
        for (int c = 0; c < LCD_COLS; c++) {
            grid->ch[r][c] = ' ';
            grid->fg[r][c] = fg;
            grid->bg[r][c] = bg;
        }
    }
}

void lcd_text_scroll(lcd_text_grid_t *grid, int rows, uint32_t fg, uint32_t bg) {
    if (!grid || rows <= 0) return;
    if (rows > LCD_ROWS) rows = LCD_ROWS;
    if (rows > 1) {
        size_t cells = (size_t)(rows - 1) * LCD_COLS;
        memmove(&grid->ch[0][0], &grid->ch[1][0], cells * sizeof grid->ch[0][0]);
        memmove(&grid->fg[0][0], &grid->fg[1][0], cells * sizeof grid->fg[0][0]);
        memmove(&grid->bg[0][0], &grid->bg[1][0], cells * sizeof grid->bg[0][0]);
    }
    for (int c = 0; c < LCD_COLS; c++) {
        grid->ch[rows - 1][c] = ' ';
        grid->fg[rows - 1][c] = fg;
        grid->bg[rows - 1][c] = bg;
    }
}

void lcd_text_set(lcd_text_grid_t *grid, int row, int col, char ch, uint32_t fg, uint32_t bg) {
    if (!grid || row < 0 || row >= LCD_ROWS || col < 0 || col >= LCD_COLS) return;
    grid->ch[row][col] = ch;
    grid->fg[row][col] = fg;
    grid->bg[row][col] = bg;
}

bool lcd_text_get(const lcd_text_grid_t *grid, int row, int col, lcd_text_cell_t *out) {
    if (!grid || !out || row < 0 || row >= LCD_ROWS || col < 0 || col >= LCD_COLS) return false;
    out->ch = grid->ch[row][col];
    out->fg = grid->fg[row][col];
    out->bg = grid->bg[row][col];
    return true;
}

bool lcd_text_render_scanline(const lcd_text_grid_t *grid, int row, int glyph_row, uint8_t *rgb,
                              lcd_text_glyph_fn glyph, void *ctx) {
    if (!grid || !rgb || !glyph || row < 0 || row >= LCD_ROWS || glyph_row < 0 ||
        glyph_row >= LCD_CHAR_H)
        return false;

    size_t idx = 0;
    for (int col = 0; col < LCD_COLS; col++) {
        const char cell_ch = grid->ch[row][col];
        const uint32_t cell_fg = grid->fg[row][col];
        const uint32_t cell_bg = grid->bg[row][col];
        const uint8_t *rows = glyph(ctx, lcd_text_normalize(cell_ch));
        if (!rows) rows = _blank_glyph;
        uint8_t bits = rows[glyph_row];

        uint8_t fr = (uint8_t)((cell_fg >> 16) & 0xFC);
        uint8_t fgc = (uint8_t)((cell_fg >> 8) & 0xFC);
        uint8_t fb = (uint8_t)(cell_fg & 0xFC);
        uint8_t br = (uint8_t)((cell_bg >> 16) & 0xFC);
        uint8_t bgc = (uint8_t)((cell_bg >> 8) & 0xFC);
        uint8_t bb = (uint8_t)(cell_bg & 0xFC);

        for (int bit = 0; bit < LCD_CHAR_W; bit++) {
            bool on = (bits & (0x80u >> bit)) != 0;
            rgb[idx++] = on ? fr : br;
            rgb[idx++] = on ? fgc : bgc;
            rgb[idx++] = on ? fb : bb;
        }
    }
    return idx == (size_t)LCD_WIDTH * 3u;
}

bool lcd_text_cursor_cell(const lcd_text_grid_t *grid, int col, int row, bool visible, bool block,
                          char *ch, uint32_t *fg, uint32_t *bg) {
    lcd_text_cell_t cell;
    if (!lcd_text_get(grid, row, col, &cell)) return false;

    char draw_ch = lcd_text_normalize(cell.ch);
    uint32_t draw_fg = cell.fg;
    uint32_t draw_bg = cell.bg;
    if (visible) {
        if (block) {
            draw_fg = cell.bg;
            draw_bg = cell.fg;
        } else {
            draw_ch = '_';
        }
    }
    if (ch) *ch = draw_ch;
    if (fg) *fg = draw_fg;
    if (bg) *bg = draw_bg;
    return true;
}
