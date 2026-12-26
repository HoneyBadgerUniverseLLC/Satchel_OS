// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "core/zip_small.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t in[ZIP_SMALL_ARCHIVE_MAX + 1], out[ZIP_SMALL_ARCHIVE_MAX];
static unsigned polls;
static bool cancel(void *ctx) {
    unsigned max = *(unsigned *)ctx;
    ++polls;
    return max && polls >= max;
}
int main(int argc, char **argv) {
    assert(argc == 6);
    FILE *f = fopen(argv[2], "rb");
    assert(f);
    size_t n = fread(in, 1, sizeof in, f);
    assert(!ferror(f));
    fclose(f);
    unsigned limit = (unsigned)strtoul(argv[5], NULL, 10);
    uint32_t written = 0;
    zip_small_result_t r;
    if (!strcmp(argv[1], "pack") || !strcmp(argv[1], "store"))
        r = zip_small_pack(argv[4], in, (uint32_t)n, out, sizeof out, !strcmp(argv[1], "pack"),
                           &written, cancel, &limit);
    else if (!strcmp(argv[1], "chunk"))
        r = zip_deflate_chunk(in, (uint32_t)n, out, sizeof out, &written, true,
                              cancel, &limit);
    else
        r = zip_small_extract(in, (uint32_t)n, (uint32_t)strtoul(argv[4], NULL, 10), out,
                              ZIP_SMALL_FILE_MAX, &written, cancel, &limit);
    printf("%d %u %s (polls=%u)\n", (int)r, written, zip_small_message(r), polls);
    if (r != ZIP_SMALL_OK) {
        assert(!written);
        return (int)r;
    }
    f = fopen(argv[3], "wb");
    assert(f);
    assert(fwrite(out, 1, written, f) == written);
    assert(fclose(f) == 0);
    return 0;
}
