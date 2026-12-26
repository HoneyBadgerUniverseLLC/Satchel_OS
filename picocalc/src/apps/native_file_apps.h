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

/* Shared Commander/ZIP Desk workflows. No public ABI changes. */
typedef struct {
    char name[128];
    bool directory;
    uint32_t size;
} native_zip_source_t;
void native_file_progress(const mapp_api_t *a, const char *phase, uint32_t done, uint32_t total);
void native_zip_pack_selection(const mapp_api_t *a, const char *source_dir, const char *archive,
                               const native_zip_source_t *items, unsigned count);
void native_zip_browser(const mapp_api_t *a, const char *archive, const char *destination_dir);

#ifdef SATCHEL_FILEQA
void native_fileqa_run(const mapp_api_t *a,const char *arg);
#endif
