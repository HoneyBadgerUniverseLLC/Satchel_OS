// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#pragma once
#include <stdbool.h>
#include <stdint.h>
#define ZIP_SMALL_FILE_MAX 8192u
#define ZIP_SMALL_ARCHIVE_MAX 12288u
typedef bool (*zip_cancel_fn)(void *ctx);
typedef enum {
    ZIP_SMALL_OK,
    ZIP_SMALL_INVALID,
    ZIP_SMALL_LIMIT,
    ZIP_SMALL_UNSUPPORTED,
    ZIP_SMALL_CRC,
    ZIP_SMALL_CANCELLED
} zip_small_result_t;
zip_small_result_t zip_small_pack(const char *name, const uint8_t *data, uint32_t n, uint8_t *out,
                                  uint32_t cap, bool compress, uint32_t *written,
                                  zip_cancel_fn cancel, void *ctx);
zip_small_result_t zip_small_extract(const uint8_t *zip, uint32_t n, uint32_t entry, uint8_t *out,
                                     uint32_t cap, uint32_t *written, zip_cancel_fn cancel,
                                     void *ctx);
const char *zip_small_message(zip_small_result_t r);

/* Append a freshly packed single-file archive to an existing generated archive.
 * Pass *used=0 for the first file. Scratch and archive must not overlap. */
zip_small_result_t zip_small_append(uint8_t *archive, uint32_t cap, uint32_t *used,
                                    const uint8_t *single, uint32_t n);
zip_small_result_t zip_small_count(const uint8_t *zip, uint32_t n, uint32_t *count);
/* Batch extraction returns the checked relative path and directory flag. */
zip_small_result_t zip_small_extract_named(const uint8_t *zip, uint32_t n, uint32_t entry,
                                           uint8_t *out, uint32_t cap, uint32_t *written,
                                           char name[128], bool *directory, zip_cancel_fn cancel,
                                           void *ctx);

/* Internal streaming helpers: exact read/write callbacks; caller owns the
 * 32 KiB DEFLATE history window. Chunk encoder resets history per block. */
#define ZIP_STREAM_CHUNK 4096u
typedef bool (*zip_read_fn)(void *ctx, uint8_t *data, uint32_t n);
typedef bool (*zip_write_fn)(void *ctx, const uint8_t *data, uint32_t n);
uint32_t zip_crc_update(uint32_t crc, const uint8_t *p, uint32_t n);
bool zip_safe_name(const uint8_t *p, uint32_t n, bool flat);
zip_small_result_t zip_deflate_chunk(const uint8_t *p, uint32_t n, uint8_t *out, uint32_t cap,
                                     uint32_t *used, bool final, zip_cancel_fn cancel, void *ctx);
zip_small_result_t zip_inflate_stream(zip_read_fn read, void *read_ctx, uint32_t packed,
                                      zip_write_fn write, void *write_ctx, uint32_t plain,
                                      uint32_t expected_crc, uint8_t *window, zip_cancel_fn cancel,
                                      void *cancel_ctx);
