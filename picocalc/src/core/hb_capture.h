#pragma once
/*
 * core/hb_capture.h — explicit, bounded HB Link screen snapshot framing.
 *
 * An explicit `hbcapture` shell command sends one versioned snapshot of the
 * LCD text-cell grid over the serial console. Nothing is transmitted unless
 * the command is invoked; there is no background sender or frame timer.
 *
 * Wire format (all integers big-endian):
 *
 *   header (24 bytes)
 *     0..3   magic "HBSN"
 *     4      protocol version (1)
 *     5      payload kind (1 = glyph cells)
 *     6..7   flags (0)
 *     8..9   pixel width (cols * 8)
 *     10..11 pixel height (rows * 16)
 *     12..13 columns (1..40)
 *     14..15 rows (1..20)
 *     16..19 payload length (cols * rows * 22)
 *     20..23 CRC-32 of header bytes 0..19
 *   payload (row-major cells, 22 bytes each)
 *     0..15  glyph bitmap (16 rows, bit 7 is the leftmost pixel)
 *     16..18 foreground RGB666 (low two bits cleared, matching the panel)
 *     19..21 background RGB666
 *   trailer (4 bytes)
 *     CRC-32 of payload bytes
 *
 * The payload is streamed cell by cell, so RAM use is bounded regardless of
 * screen content. Header and payload CRCs let the host reject corruption or
 * truncation before writing any output file.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HB_CAPTURE_MAGIC "HBSN"
#define HB_CAPTURE_MAGIC_LEN 4u
#define HB_CAPTURE_VERSION 1u
#define HB_CAPTURE_KIND_CELLS 1u

#define HB_CAPTURE_HEADER_SIZE 24u
#define HB_CAPTURE_TRAILER_SIZE 4u
#define HB_CAPTURE_GLYPH_BYTES 16u
#define HB_CAPTURE_CELL_BYTES 22u
#define HB_CAPTURE_MAX_COLS 40u
#define HB_CAPTURE_MAX_ROWS 20u
#define HB_CAPTURE_MAX_WIDTH (HB_CAPTURE_MAX_COLS * 8u)
#define HB_CAPTURE_MAX_HEIGHT (HB_CAPTURE_MAX_ROWS * 16u)
#define HB_CAPTURE_MAX_PAYLOAD (HB_CAPTURE_MAX_COLS * HB_CAPTURE_MAX_ROWS * HB_CAPTURE_CELL_BYTES)

#define HB_CAPTURE_OFF_MAGIC 0u
#define HB_CAPTURE_OFF_VERSION 4u
#define HB_CAPTURE_OFF_KIND 5u
#define HB_CAPTURE_OFF_FLAGS 6u
#define HB_CAPTURE_OFF_WIDTH 8u
#define HB_CAPTURE_OFF_HEIGHT 10u
#define HB_CAPTURE_OFF_COLS 12u
#define HB_CAPTURE_OFF_ROWS 14u
#define HB_CAPTURE_OFF_PAYLOAD_LEN 16u
#define HB_CAPTURE_OFF_HEADER_CRC 20u

typedef enum {
    HB_CAPTURE_OK = 0,
    HB_CAPTURE_ERR_ARG = -1,
    HB_CAPTURE_ERR_MAGIC = -2,
    HB_CAPTURE_ERR_VERSION = -3,
    HB_CAPTURE_ERR_KIND = -4,
    HB_CAPTURE_ERR_LAYOUT = -5,
    HB_CAPTURE_ERR_CRC = -6,
    HB_CAPTURE_ERR_IO = -7,
    HB_CAPTURE_ERR_CANCELLED = -8,
} hb_capture_result_t;

typedef struct {
    uint8_t version;
    uint8_t kind;
    uint16_t flags;
    uint16_t width;
    uint16_t height;
    uint16_t cols;
    uint16_t rows;
    uint32_t payload_len;
} hb_capture_info_t;

/* Standard CRC-32/ISO-HDLC (zlib polynomial 0xEDB88320). */
uint32_t hb_capture_crc32(const uint8_t *data, size_t len);

/* Fill a 24-byte header including its CRC for the supplied geometry. */
void hb_capture_build_header(uint8_t header[HB_CAPTURE_HEADER_SIZE], uint16_t width,
                             uint16_t height, uint16_t cols, uint16_t rows, uint32_t payload_len);

/* Validate magic, version, kind, header CRC and bounded geometry. */
hb_capture_result_t hb_capture_parse_header(const uint8_t header[HB_CAPTURE_HEADER_SIZE],
                                            hb_capture_info_t *out);

/* Encode one cell payload record with panel-masked RGB666 colours. */
void hb_capture_encode_cell(uint8_t out[HB_CAPTURE_CELL_BYTES],
                            const uint8_t glyph[HB_CAPTURE_GLYPH_BYTES], uint32_t fg, uint32_t bg);

/*
 * Stream a complete frame through caller callbacks.
 *
 * `cell` must fill one 16-byte glyph bitmap plus foreground/background colours;
 * returning false aborts with HB_CAPTURE_ERR_IO. `write` returns 0 on success
 * or a non-zero value on failure. `cancel` is optional and is polled before
 * each cell; returning true aborts with HB_CAPTURE_ERR_CANCELLED.
 */
typedef bool (*hb_capture_cell_fn)(void *ctx, uint16_t col, uint16_t row,
                                   uint8_t glyph[HB_CAPTURE_GLYPH_BYTES], uint32_t *fg,
                                   uint32_t *bg);
typedef int (*hb_capture_write_fn)(void *ctx, const uint8_t *data, size_t len);
typedef bool (*hb_capture_cancel_fn)(void *ctx);

typedef struct {
    hb_capture_write_fn write;
    void *write_ctx;
    hb_capture_cell_fn cell;
    void *cell_ctx;
    hb_capture_cancel_fn cancel; /* optional */
    void *cancel_ctx;
    uint16_t width;
    uint16_t height;
    uint16_t cols;
    uint16_t rows;
} hb_capture_stream_t;

hb_capture_result_t hb_capture_send(const hb_capture_stream_t *stream);

#ifdef __cplusplus
}
#endif
