/*
 * core/hb_capture.c — explicit HB Link screen snapshot framing.
 */

#include "core/hb_capture.h"

#include <string.h>

static uint16_t get_be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | (uint16_t)p[1]);
}

static uint32_t get_be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | (uint32_t)p[3];
}

static void put_be16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

static void put_be32(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)(value >> 24);
    p[1] = (uint8_t)(value >> 16);
    p[2] = (uint8_t)(value >> 8);
    p[3] = (uint8_t)value;
}

static uint32_t crc32_update(uint32_t crc, const uint8_t *data, size_t len) {
    for (size_t i = 0; i < len; i++) {
        crc ^= data[i];
        for (int bit = 0; bit < 8; bit++)
            crc = (crc >> 1) ^ (0xEDB88320u & (uint32_t)-(int32_t)(crc & 1u));
    }
    return crc;
}

uint32_t hb_capture_crc32(const uint8_t *data, size_t len) {
    if (!data) return 0;
    return ~crc32_update(0xFFFFFFFFu, data, len);
}

void hb_capture_build_header(uint8_t header[HB_CAPTURE_HEADER_SIZE], uint16_t width,
                             uint16_t height, uint16_t cols, uint16_t rows, uint32_t payload_len) {
    if (!header) return;
    memset(header, 0, HB_CAPTURE_HEADER_SIZE);
    memcpy(header + HB_CAPTURE_OFF_MAGIC, HB_CAPTURE_MAGIC, HB_CAPTURE_MAGIC_LEN);
    header[HB_CAPTURE_OFF_VERSION] = HB_CAPTURE_VERSION;
    header[HB_CAPTURE_OFF_KIND] = HB_CAPTURE_KIND_CELLS;
    put_be16(header + HB_CAPTURE_OFF_FLAGS, 0);
    put_be16(header + HB_CAPTURE_OFF_WIDTH, width);
    put_be16(header + HB_CAPTURE_OFF_HEIGHT, height);
    put_be16(header + HB_CAPTURE_OFF_COLS, cols);
    put_be16(header + HB_CAPTURE_OFF_ROWS, rows);
    put_be32(header + HB_CAPTURE_OFF_PAYLOAD_LEN, payload_len);
    put_be32(header + HB_CAPTURE_OFF_HEADER_CRC,
             hb_capture_crc32(header, HB_CAPTURE_OFF_HEADER_CRC));
}

hb_capture_result_t hb_capture_parse_header(const uint8_t header[HB_CAPTURE_HEADER_SIZE],
                                            hb_capture_info_t *out) {
    if (!header || !out) return HB_CAPTURE_ERR_ARG;
    memset(out, 0, sizeof *out);

    if (memcmp(header + HB_CAPTURE_OFF_MAGIC, HB_CAPTURE_MAGIC, HB_CAPTURE_MAGIC_LEN) != 0)
        return HB_CAPTURE_ERR_MAGIC;
    if (header[HB_CAPTURE_OFF_VERSION] != HB_CAPTURE_VERSION) return HB_CAPTURE_ERR_VERSION;
    if (header[HB_CAPTURE_OFF_KIND] != HB_CAPTURE_KIND_CELLS) return HB_CAPTURE_ERR_KIND;
    if (get_be32(header + HB_CAPTURE_OFF_HEADER_CRC) !=
        hb_capture_crc32(header, HB_CAPTURE_OFF_HEADER_CRC))
        return HB_CAPTURE_ERR_CRC;

    out->version = header[HB_CAPTURE_OFF_VERSION];
    out->kind = header[HB_CAPTURE_OFF_KIND];
    out->flags = get_be16(header + HB_CAPTURE_OFF_FLAGS);
    out->width = get_be16(header + HB_CAPTURE_OFF_WIDTH);
    out->height = get_be16(header + HB_CAPTURE_OFF_HEIGHT);
    out->cols = get_be16(header + HB_CAPTURE_OFF_COLS);
    out->rows = get_be16(header + HB_CAPTURE_OFF_ROWS);
    out->payload_len = get_be32(header + HB_CAPTURE_OFF_PAYLOAD_LEN);

    if (out->flags != 0) return HB_CAPTURE_ERR_LAYOUT;
    if (out->cols < 1 || out->cols > HB_CAPTURE_MAX_COLS || out->rows < 1 ||
        out->rows > HB_CAPTURE_MAX_ROWS)
        return HB_CAPTURE_ERR_LAYOUT;
    if ((uint32_t)out->width != (uint32_t)out->cols * 8u ||
        (uint32_t)out->height != (uint32_t)out->rows * 16u)
        return HB_CAPTURE_ERR_LAYOUT;
    uint32_t expected = (uint32_t)out->cols * out->rows * HB_CAPTURE_CELL_BYTES;
    if (out->payload_len != expected || out->payload_len > HB_CAPTURE_MAX_PAYLOAD)
        return HB_CAPTURE_ERR_LAYOUT;
    return HB_CAPTURE_OK;
}

void hb_capture_encode_cell(uint8_t out[HB_CAPTURE_CELL_BYTES],
                            const uint8_t glyph[HB_CAPTURE_GLYPH_BYTES], uint32_t fg, uint32_t bg) {
    if (!out) return;
    if (glyph) memcpy(out, glyph, HB_CAPTURE_GLYPH_BYTES);
    else
        memset(out, 0, HB_CAPTURE_GLYPH_BYTES);
    out[16] = (uint8_t)((fg >> 16) & 0xFCu);
    out[17] = (uint8_t)((fg >> 8) & 0xFCu);
    out[18] = (uint8_t)(fg & 0xFCu);
    out[19] = (uint8_t)((bg >> 16) & 0xFCu);
    out[20] = (uint8_t)((bg >> 8) & 0xFCu);
    out[21] = (uint8_t)(bg & 0xFCu);
}

hb_capture_result_t hb_capture_send(const hb_capture_stream_t *stream) {
    if (!stream || !stream->write || !stream->cell) return HB_CAPTURE_ERR_ARG;
    uint16_t cols = stream->cols;
    uint16_t rows = stream->rows;
    if (cols < 1 || cols > HB_CAPTURE_MAX_COLS || rows < 1 || rows > HB_CAPTURE_MAX_ROWS)
        return HB_CAPTURE_ERR_ARG;
    if ((uint32_t)stream->width != (uint32_t)cols * 8u ||
        (uint32_t)stream->height != (uint32_t)rows * 16u)
        return HB_CAPTURE_ERR_ARG;

    uint32_t payload_len = (uint32_t)cols * rows * HB_CAPTURE_CELL_BYTES;
    uint8_t header[HB_CAPTURE_HEADER_SIZE];
    hb_capture_build_header(header, stream->width, stream->height, cols, rows, payload_len);
    if (stream->write(stream->write_ctx, header, sizeof header) != 0) return HB_CAPTURE_ERR_IO;

    uint32_t crc = 0xFFFFFFFFu;
    uint8_t out[256];
    size_t used = 0;
    for (uint16_t row = 0; row < rows; row++) {
        for (uint16_t col = 0; col < cols; col++) {
            if (stream->cancel && stream->cancel(stream->cancel_ctx))
                return HB_CAPTURE_ERR_CANCELLED;
            if (used + HB_CAPTURE_CELL_BYTES > sizeof out) {
                if (stream->write(stream->write_ctx, out, used) != 0) return HB_CAPTURE_ERR_IO;
                used = 0;
            }
            uint8_t *cell = out + used;
            uint32_t fg = 0, bg = 0;
            if (!stream->cell(stream->cell_ctx, col, row, cell, &fg, &bg)) return HB_CAPTURE_ERR_IO;
            cell[16] = (uint8_t)((fg >> 16) & 0xFCu);
            cell[17] = (uint8_t)((fg >> 8) & 0xFCu);
            cell[18] = (uint8_t)(fg & 0xFCu);
            cell[19] = (uint8_t)((bg >> 16) & 0xFCu);
            cell[20] = (uint8_t)((bg >> 8) & 0xFCu);
            cell[21] = (uint8_t)(bg & 0xFCu);
            crc = crc32_update(crc, cell, HB_CAPTURE_CELL_BYTES);
            used += HB_CAPTURE_CELL_BYTES;
        }
    }
    if (used > 0 && stream->write(stream->write_ctx, out, used) != 0) return HB_CAPTURE_ERR_IO;

    uint8_t trailer[HB_CAPTURE_TRAILER_SIZE];
    put_be32(trailer, ~crc);
    if (stream->write(stream->write_ctx, trailer, sizeof trailer) != 0) return HB_CAPTURE_ERR_IO;
    return HB_CAPTURE_OK;
}
