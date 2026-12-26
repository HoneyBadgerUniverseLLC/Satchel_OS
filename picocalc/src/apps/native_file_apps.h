// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#pragma once
#include "mapp.h"

// Firmware-internal interface, deliberately not added to the public BITE ABI.
int32_t satchel_commander_main(const mapp_api_t *a, int32_t argc, char **argv);
int32_t satchel_zipdesk_main(const mapp_api_t *a, int32_t argc, char **argv);
const char *native_file_transfer(const char *src, const char *dst, bool move, bool directory,
                                 bool *ok);
int32_t native_ensure_directory(const char *path);
int32_t native_create_verified(const char *path, const uint8_t *bytes, uint32_t len);
/* Native-only stream operations: existing output length must match offset. */
int32_t native_zip_size(int32_t handle);
bool native_zip_seek(int32_t handle, uint32_t offset);
bool native_zip_append(const char *path, uint32_t offset, const uint8_t *data, uint32_t len);
void native_zip_stream_pack(const mapp_api_t *a, bool tree);
void native_zip_stream_extract(const mapp_api_t *a);
