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
