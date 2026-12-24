/*
 * test_hb_capture.c — explicit HB Link snapshot framing, CRC and streaming.
 */

#include "core/hb_capture.h"
#include "test_util.h"

#include <string.h>

typedef struct {
    uint8_t data[512];
    size_t len;
    int writes;
    int fail_write_at;
} cap_writer_t;

static int cap_write(void *ctx, const uint8_t *data, size_t len) {
    cap_writer_t *writer = (cap_writer_t *)ctx;
    writer->writes++;
    if (writer->fail_write_at > 0 && writer->writes >= writer->fail_write_at) return -1;
    if (writer->len + len > sizeof writer->data) return -1;
    memcpy(writer->data + writer->len, data, len);
    writer->len += len;
    return 0;
}

typedef struct {
    int cells;
    int fail_at;
    int cancel_at;
} cap_source_t;

static bool cap_cell(void *ctx, uint16_t col, uint16_t row, uint8_t glyph[HB_CAPTURE_GLYPH_BYTES],
                     uint32_t *fg, uint32_t *bg) {
    cap_source_t *source = (cap_source_t *)ctx;
    source->cells++;
    if (source->fail_at > 0 && source->cells >= source->fail_at) return false;
    for (unsigned i = 0; i < HB_CAPTURE_GLYPH_BYTES; i++)
        glyph[i] = (uint8_t)(row * 16u + col + i);
    *fg = 0xFF112233u + (uint32_t)(row * 16u + col);
    *bg = 0xFF445566u + (uint32_t)(row * 16u + col);
    return true;
}

static bool cap_cancel(void *ctx) {
    cap_source_t *source = (cap_source_t *)ctx;
    return source->cancel_at > 0 && source->cells + 1 >= source->cancel_at;
}

static uint16_t be16(const uint8_t *p) {
    return (uint16_t)(((uint16_t)p[0] << 8) | p[1]);
}

static uint32_t be32(const uint8_t *p) {
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

void test_hb_capture(void) {
    static const uint8_t check[9] = {'1', '2', '3', '4', '5', '6', '7', '8', '9'};
    CHECK_EQ(hb_capture_crc32(check, sizeof check), 0xCBF43926u);

    /* Header layout, geometry bounds and CRC validation. */
    uint8_t header[HB_CAPTURE_HEADER_SIZE];
    hb_capture_info_t info;
    uint32_t full_payload = HB_CAPTURE_MAX_COLS * HB_CAPTURE_MAX_ROWS * HB_CAPTURE_CELL_BYTES;
    CHECK_EQ(full_payload, 17600u);
    hb_capture_build_header(header, HB_CAPTURE_MAX_WIDTH, HB_CAPTURE_MAX_HEIGHT,
                            HB_CAPTURE_MAX_COLS, HB_CAPTURE_MAX_ROWS, full_payload);
    CHECK(memcmp(header, HB_CAPTURE_MAGIC, HB_CAPTURE_MAGIC_LEN) == 0);
    CHECK_EQ(header[HB_CAPTURE_OFF_VERSION], HB_CAPTURE_VERSION);
    CHECK_EQ(header[HB_CAPTURE_OFF_KIND], HB_CAPTURE_KIND_CELLS);
    CHECK_EQ(be16(header + HB_CAPTURE_OFF_FLAGS), 0);
    CHECK_EQ(be16(header + HB_CAPTURE_OFF_WIDTH), 320);
    CHECK_EQ(be16(header + HB_CAPTURE_OFF_HEIGHT), 320);
    CHECK_EQ(be16(header + HB_CAPTURE_OFF_COLS), 40);
    CHECK_EQ(be16(header + HB_CAPTURE_OFF_ROWS), 20);
    CHECK_EQ(be32(header + HB_CAPTURE_OFF_PAYLOAD_LEN), 17600u);
    CHECK_EQ(be32(header + HB_CAPTURE_OFF_HEADER_CRC),
             hb_capture_crc32(header, HB_CAPTURE_OFF_HEADER_CRC));
    CHECK_EQ(hb_capture_parse_header(header, &info), HB_CAPTURE_OK);
    CHECK_EQ(info.version, 1);
    CHECK_EQ(info.kind, HB_CAPTURE_KIND_CELLS);
    CHECK_EQ(info.flags, 0);
    CHECK_EQ(info.width, 320);
    CHECK_EQ(info.height, 320);
    CHECK_EQ(info.cols, 40);
    CHECK_EQ(info.rows, 20);
    CHECK_EQ(info.payload_len, 17600u);

    CHECK_EQ(hb_capture_parse_header(NULL, &info), HB_CAPTURE_ERR_ARG);
    CHECK_EQ(hb_capture_parse_header(header, NULL), HB_CAPTURE_ERR_ARG);

    uint8_t bad[HB_CAPTURE_HEADER_SIZE];
    memcpy(bad, header, sizeof bad);
    bad[0] = 'X';
    CHECK_EQ(hb_capture_parse_header(bad, &info), HB_CAPTURE_ERR_MAGIC);
    memcpy(bad, header, sizeof bad);
    bad[HB_CAPTURE_OFF_VERSION] = 2;
    CHECK_EQ(hb_capture_parse_header(bad, &info), HB_CAPTURE_ERR_VERSION);
    memcpy(bad, header, sizeof bad);
    bad[HB_CAPTURE_OFF_KIND] = 9;
    CHECK_EQ(hb_capture_parse_header(bad, &info), HB_CAPTURE_ERR_KIND);
    memcpy(bad, header, sizeof bad);
    bad[HB_CAPTURE_OFF_HEADER_CRC] ^= 1;
    CHECK_EQ(hb_capture_parse_header(bad, &info), HB_CAPTURE_ERR_CRC);

    hb_capture_build_header(bad, 320, 320, 40, 20, full_payload);
    bad[HB_CAPTURE_OFF_FLAGS + 1] = 1;
    uint8_t rebuilt[HB_CAPTURE_HEADER_SIZE];
    memcpy(rebuilt, bad, sizeof rebuilt);
    uint32_t crc = hb_capture_crc32(rebuilt, HB_CAPTURE_OFF_HEADER_CRC);
    rebuilt[HB_CAPTURE_OFF_HEADER_CRC] = (uint8_t)(crc >> 24);
    rebuilt[HB_CAPTURE_OFF_HEADER_CRC + 1] = (uint8_t)(crc >> 16);
    rebuilt[HB_CAPTURE_OFF_HEADER_CRC + 2] = (uint8_t)(crc >> 8);
    rebuilt[HB_CAPTURE_OFF_HEADER_CRC + 3] = (uint8_t)crc;
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_ERR_LAYOUT);

    hb_capture_build_header(rebuilt, 320, 320, 41, 20, 41 * 20 * HB_CAPTURE_CELL_BYTES);
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_ERR_LAYOUT);
    hb_capture_build_header(rebuilt, 320, 320, 40, 21, 40 * 21 * HB_CAPTURE_CELL_BYTES);
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_ERR_LAYOUT);
    hb_capture_build_header(rebuilt, 319, 320, 40, 20, full_payload);
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_ERR_LAYOUT);
    hb_capture_build_header(rebuilt, 320, 320, 40, 20, full_payload - 1);
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_ERR_LAYOUT);
    hb_capture_build_header(rebuilt, 0, 0, 0, 0, 0);
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_ERR_LAYOUT);

    hb_capture_build_header(rebuilt, 16, 16, 2, 1, 2 * HB_CAPTURE_CELL_BYTES);
    CHECK_EQ(hb_capture_parse_header(rebuilt, &info), HB_CAPTURE_OK);
    CHECK_EQ(info.width, 16);
    CHECK_EQ(info.height, 16);
    CHECK_EQ(info.cols, 2);
    CHECK_EQ(info.rows, 1);
    CHECK_EQ(info.payload_len, 44u);

    /* Cell encoding clears the low two colour bits like the panel driver. */
    uint8_t glyph[HB_CAPTURE_GLYPH_BYTES];
    for (unsigned i = 0; i < sizeof glyph; i++)
        glyph[i] = (uint8_t)(0x80u + i);
    uint8_t cell[HB_CAPTURE_CELL_BYTES];
    hb_capture_encode_cell(cell, glyph, 0x123456u, 0xABCDEFu);
    CHECK(memcmp(cell, glyph, HB_CAPTURE_GLYPH_BYTES) == 0);
    CHECK_EQ(cell[16], 0x10);
    CHECK_EQ(cell[17], 0x34);
    CHECK_EQ(cell[18], 0x54);
    CHECK_EQ(cell[19], 0xA8);
    CHECK_EQ(cell[20], 0xCC);
    CHECK_EQ(cell[21], 0xEC);
    hb_capture_encode_cell(cell, NULL, 0, 0);
    for (unsigned i = 0; i < sizeof cell; i++)
        CHECK_EQ(cell[i], 0);
    hb_capture_encode_cell(NULL, glyph, 1, 2);

    /* Complete stream: exact header, row-major cells and payload CRC. */
    cap_writer_t writer;
    cap_source_t source;
    memset(&writer, 0, sizeof writer);
    memset(&source, 0, sizeof source);
    hb_capture_stream_t stream = {
        .write = cap_write,
        .write_ctx = &writer,
        .cell = cap_cell,
        .cell_ctx = &source,
        .width = 24,
        .height = 32,
        .cols = 3,
        .rows = 2,
    };
    CHECK_EQ(hb_capture_send(&stream), HB_CAPTURE_OK);
    CHECK_EQ(source.cells, 6);
    CHECK_EQ(writer.len,
             HB_CAPTURE_HEADER_SIZE + 6 * HB_CAPTURE_CELL_BYTES + HB_CAPTURE_TRAILER_SIZE);
    CHECK(writer.writes >= 2);
    CHECK_EQ(hb_capture_parse_header(writer.data, &info), HB_CAPTURE_OK);
    CHECK_EQ(info.cols, 3);
    CHECK_EQ(info.rows, 2);
    CHECK_EQ(info.width, 24);
    CHECK_EQ(info.height, 32);
    for (int row = 0; row < 2; row++) {
        for (int col = 0; col < 3; col++) {
            int index = row * 3 + col;
            const uint8_t *encoded =
                writer.data + HB_CAPTURE_HEADER_SIZE + (size_t)index * HB_CAPTURE_CELL_BYTES;
            uint8_t expected_glyph[HB_CAPTURE_GLYPH_BYTES];
            for (unsigned i = 0; i < sizeof expected_glyph; i++)
                expected_glyph[i] = (uint8_t)(row * 16 + col + i);
            uint8_t expected[HB_CAPTURE_CELL_BYTES];
            uint32_t color_seed = (uint32_t)(row * 16 + col);
            hb_capture_encode_cell(expected, expected_glyph, 0xFF112233u + color_seed,
                                   0xFF445566u + color_seed);
            CHECK(memcmp(encoded, expected, sizeof expected) == 0);
        }
    }
    const uint8_t *payload = writer.data + HB_CAPTURE_HEADER_SIZE;
    size_t payload_len = 6 * HB_CAPTURE_CELL_BYTES;
    CHECK_EQ(be32(writer.data + writer.len - HB_CAPTURE_TRAILER_SIZE),
             hb_capture_crc32(payload, payload_len));
    uint8_t corrupted[512];
    memcpy(corrupted, payload, payload_len);
    corrupted[0] ^= 0x80;
    CHECK(hb_capture_crc32(corrupted, payload_len) != hb_capture_crc32(payload, payload_len));

    /* Writer failure, source failure, cancellation and argument validation. */
    memset(&writer, 0, sizeof writer);
    memset(&source, 0, sizeof source);
    writer.fail_write_at = 1;
    CHECK_EQ(hb_capture_send(&stream), HB_CAPTURE_ERR_IO);

    memset(&writer, 0, sizeof writer);
    memset(&source, 0, sizeof source);
    writer.fail_write_at = 2;
    CHECK_EQ(hb_capture_send(&stream), HB_CAPTURE_ERR_IO);

    memset(&writer, 0, sizeof writer);
    memset(&source, 0, sizeof source);
    writer.fail_write_at = 3;
    CHECK_EQ(hb_capture_send(&stream), HB_CAPTURE_ERR_IO);
    CHECK_EQ(source.cells, 6);

    memset(&writer, 0, sizeof writer);
    memset(&source, 0, sizeof source);
    stream.cell_ctx = &source;
    source.fail_at = 3;
    CHECK_EQ(hb_capture_send(&stream), HB_CAPTURE_ERR_IO);
    CHECK_EQ(source.cells, 3);

    memset(&writer, 0, sizeof writer);
    memset(&source, 0, sizeof source);
    stream.cancel = cap_cancel;
    stream.cancel_ctx = &source;
    source.cancel_at = 4;
    CHECK_EQ(hb_capture_send(&stream), HB_CAPTURE_ERR_CANCELLED);
    CHECK(source.cells < 6);
    stream.cancel = NULL;
    stream.cancel_ctx = NULL;

    CHECK_EQ(hb_capture_send(NULL), HB_CAPTURE_ERR_ARG);
    hb_capture_stream_t bad_stream = stream;
    bad_stream.write = NULL;
    CHECK_EQ(hb_capture_send(&bad_stream), HB_CAPTURE_ERR_ARG);
    bad_stream = stream;
    bad_stream.cell = NULL;
    CHECK_EQ(hb_capture_send(&bad_stream), HB_CAPTURE_ERR_ARG);
    bad_stream = stream;
    bad_stream.width = 23;
    CHECK_EQ(hb_capture_send(&bad_stream), HB_CAPTURE_ERR_ARG);
    bad_stream = stream;
    bad_stream.cols = 41;
    CHECK_EQ(hb_capture_send(&bad_stream), HB_CAPTURE_ERR_ARG);
    bad_stream = stream;
    bad_stream.rows = 21;
    CHECK_EQ(hb_capture_send(&bad_stream), HB_CAPTURE_ERR_ARG);
    bad_stream = stream;
    bad_stream.cols = 0;
    CHECK_EQ(hb_capture_send(&bad_stream), HB_CAPTURE_ERR_ARG);
}
