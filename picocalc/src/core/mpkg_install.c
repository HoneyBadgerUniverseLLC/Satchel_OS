/*
 * core/mpkg_install.c — BITE pre-install checks and staged package swaps.
 */

#include "core/mpkg_install.h"

#include <stdio.h>
#include <string.h>

#include "core/filehash.h"
#include "fat.h"

static mpkg_bite_status_t _map_image_status(mapp_image_status_t status) {
    switch (status) {
    case MAPP_IMAGE_OK:
        return MPKG_BITE_OK;
    case MAPP_IMAGE_BAD_MAGIC:
        return MPKG_BITE_BAD_MAGIC;
    case MAPP_IMAGE_BAD_VERSION:
        return MPKG_BITE_BAD_VERSION;
    case MAPP_IMAGE_BAD_LAYOUT:
        return MPKG_BITE_BAD_LAYOUT;
    case MAPP_IMAGE_BAD_ABI:
        return MPKG_BITE_BAD_ABI;
    case MAPP_IMAGE_BAD_FIRMWARE:
        return MPKG_BITE_BAD_FIRMWARE;
    case MAPP_IMAGE_BAD_ARCH:
        return MPKG_BITE_BAD_ARCH;
    case MAPP_IMAGE_BAD_CAPABILITIES:
        return MPKG_BITE_BAD_CAPABILITIES;
    case MAPP_IMAGE_BAD_MEMORY:
        return MPKG_BITE_BAD_MEMORY;
    default:
        return MPKG_BITE_BAD_LAYOUT;
    }
}

mpkg_bite_status_t mpkg_validate_bite_header(const uint8_t *header, size_t header_len,
                                             uint32_t file_size, const mapp_loader_info_t *loader) {
    if (!header || !loader) return MPKG_BITE_BAD_ARG;
    if (header_len < MAPP_HEADER_SIZE_V1) return MPKG_BITE_SHORT;

    uint8_t raw[MAPP_HEADER_SIZE];
    memset(raw, 0, sizeof raw);
    size_t copy = header_len < sizeof raw ? header_len : sizeof raw;
    memcpy(raw, header, copy);

    mapp_image_header_t parsed;
    mapp_image_parse_header(&parsed, raw);
    if (parsed.version >= 2 && header_len < MAPP_HEADER_SIZE) return MPKG_BITE_SHORT;
    parsed.file_size = file_size;
    return _map_image_status(mapp_image_validate(&parsed, loader));
}

const char *mpkg_bite_status_text(mpkg_bite_status_t status) {
    switch (status) {
    case MPKG_BITE_OK:
        return "compatible BITE";
    case MPKG_BITE_BAD_ARG:
        return "invalid BITE check";
    case MPKG_BITE_SHORT:
        return "BITE header is truncated";
    case MPKG_BITE_BAD_MAGIC:
        return "not a BITE or legacy MAPP file";
    case MPKG_BITE_BAD_VERSION:
        return "unsupported BITE format version";
    case MPKG_BITE_BAD_LAYOUT:
        return "corrupt BITE header or image size";
    case MPKG_BITE_BAD_ABI:
        return "needs a newer ABI than this firmware";
    case MPKG_BITE_BAD_FIRMWARE:
        return "firmware version is outside the app range";
    case MPKG_BITE_BAD_ARCH:
        return "built for a different processor";
    case MPKG_BITE_BAD_CAPABILITIES:
        return "requires a capability this firmware lacks";
    case MPKG_BITE_BAD_MEMORY:
        return "needs more memory than this loader provides";
    default:
        return "invalid BITE executable";
    }
}

bool mpkg_swap_paths_init(mpkg_swap_paths_t *out, const char *path) {
    if (!out || !path || !*path) return false;
    int n = snprintf(out->path, sizeof out->path, "%s", path);
    if (n < 0 || (size_t)n >= sizeof out->path) return false;
    n = snprintf(out->stage, sizeof out->stage, "%s.tmp", path);
    if (n < 0 || (size_t)n >= sizeof out->stage) {
        out->path[0] = '\0';
        return false;
    }
    n = snprintf(out->backup, sizeof out->backup, "%s.bak", path);
    if (n < 0 || (size_t)n >= sizeof out->backup) {
        out->path[0] = '\0';
        out->stage[0] = '\0';
        return false;
    }
    return true;
}

static bool _fs_ready(const mpkg_fs_ops_t *fs, const void *ctx, const mpkg_swap_paths_t *paths) {
    return fs && ctx && paths && fs->exists && fs->rename && fs->unlink && paths->path[0] &&
           paths->stage[0] && paths->backup[0];
}

mpkg_swap_result_t mpkg_commit_staged(const mpkg_fs_ops_t *fs, void *ctx,
                                      const mpkg_swap_paths_t *paths) {
    if (!_fs_ready(fs, ctx, paths)) return MPKG_SWAP_ERR_ARG;
    if (!fs->exists(ctx, paths->stage)) return MPKG_SWAP_ERR_ARG;

    bool had_old = fs->exists(ctx, paths->path);
    if (had_old) {
        if (fs->exists(ctx, paths->backup) && fs->unlink(ctx, paths->backup) != 0)
            return MPKG_SWAP_ERR_BACKUP;
        if (fs->rename(ctx, paths->path, paths->backup) != 0) return MPKG_SWAP_ERR_BACKUP;
    }

    if (fs->rename(ctx, paths->stage, paths->path) != 0) {
        if (had_old) {
            if (fs->rename(ctx, paths->backup, paths->path) != 0) return MPKG_SWAP_ERR_ROLLBACK;
            return MPKG_SWAP_ERR_REPLACE;
        }
        return MPKG_SWAP_ERR_REPLACE;
    }

    if (had_old && fs->exists(ctx, paths->backup) && fs->unlink(ctx, paths->backup) != 0)
        return MPKG_SWAP_ERR_CLEANUP;
    return MPKG_SWAP_OK;
}

mpkg_recover_result_t mpkg_recover_staged(const mpkg_fs_ops_t *fs, void *ctx,
                                          const mpkg_swap_paths_t *paths) {
    if (!_fs_ready(fs, ctx, paths)) return MPKG_RECOVER_ERROR;

    bool has_path = fs->exists(ctx, paths->path);
    bool has_stage = fs->exists(ctx, paths->stage);
    bool has_backup = fs->exists(ctx, paths->backup);

    if (has_path) {
        mpkg_recover_result_t result = MPKG_RECOVER_NONE;
        if (has_backup) {
            if (fs->unlink(ctx, paths->backup) != 0) return MPKG_RECOVER_ERROR;
            result = MPKG_RECOVER_CLEANED_BACKUP;
        }
        if (has_stage) {
            if (fs->unlink(ctx, paths->stage) != 0) return MPKG_RECOVER_ERROR;
            if (result == MPKG_RECOVER_NONE) result = MPKG_RECOVER_CLEANED_STAGE;
        }
        return result;
    }

    if (has_backup) {
        if (fs->rename(ctx, paths->backup, paths->path) != 0) return MPKG_RECOVER_ERROR;
        if (has_stage) (void)fs->unlink(ctx, paths->stage);
        return MPKG_RECOVER_RESTORED_BACKUP;
    }

    if (has_stage) {
        if (fs->unlink(ctx, paths->stage) != 0) return MPKG_RECOVER_ERROR;
        return MPKG_RECOVER_CLEANED_STAGE;
    }
    return MPKG_RECOVER_NONE;
}

/* The FAT driver exposes one mounted volume, so the context identifies that
   volume while keeping the non-null contract of the swap helpers. */
typedef struct {
    int volume;
} mpkg_fat_fs_ctx_t;

static mpkg_fat_fs_ctx_t _fat_fs_ctx = {.volume = 0};

void *mpkg_fat_fs_context(void) {
    return &_fat_fs_ctx;
}

static bool _fat_exists(void *ctx, const char *path) {
    (void)ctx;
    fat_file_t file;
    return fat_open(path, &file) == FAT_OK;
}

static int _fat_rename(void *ctx, const char *from, const char *to) {
    (void)ctx;
    return fat_rename(from, to) == FAT_OK ? 0 : -1;
}

static int _fat_unlink(void *ctx, const char *path) {
    (void)ctx;
    fat_result_t r = fat_unlink(path);
    return (r == FAT_OK || r == FAT_ERR_NOTFOUND) ? 0 : -1;
}

static const mpkg_fs_ops_t _FAT_FS_OPS = {
    .exists = _fat_exists,
    .rename = _fat_rename,
    .unlink = _fat_unlink,
};

const mpkg_fs_ops_t *mpkg_fat_fs_ops(void) {
    return &_FAT_FS_OPS;
}

void mpkg_loader_info_current(mapp_loader_info_t *info) {
    if (!info) return;
    memset(info, 0, sizeof *info);
    info->firmware_version = MAPP_VERSION_PACK(MAPP_FW_MAJOR, MAPP_FW_MINOR, MAPP_FW_PATCH);
    info->capabilities = MAPP_CAP_DISPLAY | MAPP_CAP_FILES | MAPP_CAP_KEYS | MAPP_CAP_TIMER |
                         MAPP_CAP_GFX | MAPP_CAP_AUDIO | MAPP_CAP_AUDIO_MIXER | MAPP_CAP_YIELD;
#ifdef PICO_CYW43_SUPPORTED
    info->capabilities |= MAPP_CAP_NETWORK;
#endif
    info->arena_bytes = MAPP_IMAGE_ARENA_MAX;
    info->target_arch = MAPP_ARCH_THUMB;
}

mpkg_bite_status_t mpkg_validate_bite_file(const char *path, uint32_t file_size) {
    if (!path) return MPKG_BITE_BAD_ARG;
    fat_file_t file;
    if (fat_open(path, &file) != FAT_OK) return MPKG_BITE_BAD_LAYOUT;
    uint8_t header[MAPP_HEADER_SIZE];
    int32_t got = fat_read(&file, header, sizeof header);
    size_t header_len = got > 0 ? (size_t)got : 0;
    mapp_loader_info_t loader;
    mpkg_loader_info_current(&loader);
    return mpkg_validate_bite_header(header, header_len, file_size, &loader);
}

bool mpkg_ensure_dir(mpkg_kind_t kind) {
    const char *dir = mpkg_kind_dir(kind);
    if (!*dir) return false;
    fat_result_t r = fat_is_dir(dir);
    if (r == FAT_OK) return true;
    r = fat_mkdir(dir);
    return r == FAT_OK || r == FAT_ERR_EXISTS;
}

static bool _fat_file_exists(const char *path) {
    fat_file_t file;
    return fat_open(path, &file) == FAT_OK;
}

static bool _fat_hash_file(const char *path, uint8_t out_digest[SHA256_DIGEST_SIZE],
                           uint32_t *out_size) {
    fat_file_t file;
    if (fat_open(path, &file) != FAT_OK) return false;
    return filehash_fat_file(&file, out_digest, out_size);
}

/* Copy a local catalogue artifact into the staged file, hashing as it goes. */
static int _copy_local_to_stage(const char *src, const char *stage, uint32_t expected,
                                uint8_t out_digest[SHA256_DIGEST_SIZE]) {
    (void)fat_unlink(stage);
    fat_file_t in;
    if (fat_open(src, &in) != FAT_OK) return -1;
    sha256_ctx_t hash;
    sha256_init(&hash);
    uint8_t chunk[256];
    uint32_t total = 0;
    for (;;) {
        int32_t n = fat_read(&in, chunk, sizeof chunk);
        if (n == FAT_ERR_EOF) break;
        if (n < 0) {
            (void)fat_unlink(stage);
            return -1;
        }
        if (n == 0) break;
        if (expected && total + (uint32_t)n > expected) {
            (void)fat_unlink(stage);
            return -1;
        }
        if (fat_append(stage, chunk, (uint32_t)n) != FAT_OK) {
            (void)fat_unlink(stage);
            return -1;
        }
        sha256_update(&hash, chunk, (size_t)n);
        total += (uint32_t)n;
    }
    sha256_final(&hash, out_digest);
    if (expected && total != expected) {
        (void)fat_unlink(stage);
        return -1;
    }
    return (int)total;
}

mpkg_local_result_t mpkg_install_local_artifact(mpkg_local_install_t *out,
                                                const mpkg_package_t *pkg,
                                                const char *catalog_path) {
    if (!out || !pkg || !catalog_path) return MPKG_LOCAL_BAD_ARG;
    memset(out, 0, sizeof *out);
    if (!mpkg_package_path(pkg, out->path, sizeof out->path))
        return out->result = MPKG_LOCAL_BAD_ARG;
    if (!mpkg_swap_paths_init(&out->swap, out->path)) return out->result = MPKG_LOCAL_BAD_ARG;

    mpkg_recover_result_t recovered =
        mpkg_recover_staged(mpkg_fat_fs_ops(), mpkg_fat_fs_context(), &out->swap);
    if (recovered == MPKG_RECOVER_ERROR) return out->result = MPKG_LOCAL_RECOVER_ERROR;
    out->recovered_backup = recovered == MPKG_RECOVER_RESTORED_BACKUP;

    if (!mpkg_ensure_dir(pkg->kind)) return out->result = MPKG_LOCAL_IO_ERROR;

    char local[MPKG_PATH_MAX];
    if (!mpkg_local_artifact_path(catalog_path, pkg, local, sizeof local) ||
        !_fat_file_exists(local))
        return out->result = MPKG_LOCAL_MISSING;

    bool copied = strcmp(local, out->path) != 0;
    if (!copied) {
        uint32_t actual = 0;
        if (!_fat_hash_file(local, out->digest, &actual) || actual != pkg->size ||
            !sha256_hex_equal(pkg->sha256, out->digest))
            return out->result = MPKG_LOCAL_MISMATCH;
        out->size = actual;
        if (pkg->kind == MPKG_KIND_MAPP) {
            out->bite = mpkg_validate_bite_file(local, actual);
            if (out->bite != MPKG_BITE_OK) return out->result = MPKG_LOCAL_BAD_BITE;
        }
        out->in_place = true;
        return out->result = MPKG_LOCAL_OK;
    }

    int len = _copy_local_to_stage(local, out->swap.stage, pkg->size, out->digest);
    if (len < 0) return out->result = MPKG_LOCAL_MISMATCH;
    out->size = (uint32_t)len;
    if (out->size != pkg->size || !sha256_hex_equal(pkg->sha256, out->digest)) {
        (void)fat_unlink(out->swap.stage);
        return out->result = MPKG_LOCAL_MISMATCH;
    }
    if (pkg->kind == MPKG_KIND_MAPP) {
        out->bite = mpkg_validate_bite_file(out->swap.stage, out->size);
        if (out->bite != MPKG_BITE_OK) {
            (void)fat_unlink(out->swap.stage);
            return out->result = MPKG_LOCAL_BAD_BITE;
        }
    }

    mpkg_swap_result_t swapped =
        mpkg_commit_staged(mpkg_fat_fs_ops(), mpkg_fat_fs_context(), &out->swap);
    switch (swapped) {
    case MPKG_SWAP_OK:
        return out->result = MPKG_LOCAL_OK;
    case MPKG_SWAP_ERR_CLEANUP:
        return out->result = MPKG_LOCAL_COMMIT_CLEANUP;
    case MPKG_SWAP_ERR_BACKUP:
        (void)fat_unlink(out->swap.stage);
        return out->result = MPKG_LOCAL_COMMIT_BACKUP;
    case MPKG_SWAP_ERR_ROLLBACK:
        (void)fat_unlink(out->swap.stage);
        return out->result = MPKG_LOCAL_COMMIT_ROLLBACK;
    default:
        (void)fat_unlink(out->swap.stage);
        return out->result = MPKG_LOCAL_COMMIT_REPLACE;
    }
}

mpkg_commit_artifact_result_t mpkg_commit_staged_artifact(const mpkg_package_t *pkg,
                                                          const mpkg_swap_paths_t *swap,
                                                          uint32_t size) {
    mpkg_commit_artifact_result_t result = {
        .bite = MPKG_BITE_OK,
        .swap = MPKG_SWAP_ERR_ARG,
    };
    if (!pkg || !swap) return result;
    if (pkg->kind == MPKG_KIND_MAPP) {
        result.bite = mpkg_validate_bite_file(swap->stage, size);
        if (result.bite != MPKG_BITE_OK) {
            (void)fat_unlink(swap->stage);
            return result;
        }
    }
    result.swap = mpkg_commit_staged(mpkg_fat_fs_ops(), mpkg_fat_fs_context(), swap);
    if (result.swap == MPKG_SWAP_ERR_BACKUP || result.swap == MPKG_SWAP_ERR_REPLACE ||
        result.swap == MPKG_SWAP_ERR_ROLLBACK || result.swap == MPKG_SWAP_ERR_ARG)
        (void)fat_unlink(swap->stage);
    return result;
}
