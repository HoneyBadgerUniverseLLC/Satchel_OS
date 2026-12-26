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
