#pragma once
/*
 * core/mpkg_install.h — BITE pre-install checks and staged package swaps.
 *
 * The `mpkg` application owns HTTPS/local reads, FAT calls and the display.
 * The decisions that protect a card from a bad install — whether a staged
 * BITE matches this firmware/board, and how to replace a file without losing
 * the previous copy on failure or interruption — live here so host tests can
 * exercise every failure boundary.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "core/mapp_image.h"
#include "core/mpkg.h"
#include "core/sha256.h"

/* Result of validating the header of a staged native package. */
typedef enum {
    MPKG_BITE_OK = 0,
    MPKG_BITE_BAD_ARG,
    MPKG_BITE_SHORT,
    MPKG_BITE_BAD_MAGIC,
    MPKG_BITE_BAD_VERSION,
    MPKG_BITE_BAD_LAYOUT,
    MPKG_BITE_BAD_ABI,
    MPKG_BITE_BAD_FIRMWARE,
    MPKG_BITE_BAD_ARCH,
    MPKG_BITE_BAD_CAPABILITIES,
    MPKG_BITE_BAD_MEMORY,
} mpkg_bite_status_t;

/*
 * Validate the first bytes of a staged native artifact against `loader`.
 * `header` holds `header_len` bytes read from the file; `file_size` is the
 * complete artifact length from the directory entry.
 */
mpkg_bite_status_t mpkg_validate_bite_header(const uint8_t *header, size_t header_len,
                                             uint32_t file_size, const mapp_loader_info_t *loader);
const char *mpkg_bite_status_text(mpkg_bite_status_t status);

typedef struct {
    char path[MPKG_PATH_MAX];
    char stage[MPKG_PATH_MAX];
    char backup[MPKG_PATH_MAX];
} mpkg_swap_paths_t;

/* Build "<path>.tmp" and "<path>.bak" names, or false if too long. */
bool mpkg_swap_paths_init(mpkg_swap_paths_t *out, const char *path);

/* Filesystem callbacks for the swap transaction. Returns 0 on success. */
typedef struct {
    bool (*exists)(void *ctx, const char *path);
    int (*rename)(void *ctx, const char *from, const char *to);
    int (*unlink)(void *ctx, const char *path);
} mpkg_fs_ops_t;

typedef enum {
    MPKG_SWAP_OK = 0,
    MPKG_SWAP_ERR_ARG,
    MPKG_SWAP_ERR_BACKUP,   /* old copy was not moved; it is still in place */
    MPKG_SWAP_ERR_REPLACE,  /* new copy failed; old copy was restored */
    MPKG_SWAP_ERR_ROLLBACK, /* new copy failed and old restore also failed */
    MPKG_SWAP_ERR_CLEANUP,  /* install succeeded; old backup cleanup pending */
} mpkg_swap_result_t;

/*
 * Replace `paths->path` with the already-staged file at `paths->stage`.
 * Any existing file is moved to `paths->backup` first and restored if the
 * final rename fails. A successful replace removes the backup; if that
 * cleanup fails the new file remains active and MPKG_SWAP_ERR_CLEANUP is
 * returned so the next recovery pass can remove the stale backup.
 */
mpkg_swap_result_t mpkg_commit_staged(const mpkg_fs_ops_t *fs, void *ctx,
                                      const mpkg_swap_paths_t *paths);

typedef enum {
    MPKG_RECOVER_NONE = 0,
    MPKG_RECOVER_CLEANED_STAGE,
    MPKG_RECOVER_CLEANED_BACKUP,
    MPKG_RECOVER_RESTORED_BACKUP,
    MPKG_RECOVER_ERROR,
} mpkg_recover_result_t;

/*
 * Repair leftovers from an interrupted commit: restore the backup when the
 * destination is missing, otherwise discard stale stage/backup files.
 */
mpkg_recover_result_t mpkg_recover_staged(const mpkg_fs_ops_t *fs, void *ctx,
                                          const mpkg_swap_paths_t *paths);

/*
 * FAT-backed operations and the stable non-null context for the mounted SD
 * volume. The generic swap helpers require a valid context; production code
 * and the host integration tests use these same helpers.
 */
const mpkg_fs_ops_t *mpkg_fat_fs_ops(void);
void *mpkg_fat_fs_context(void);

/* Loader capability description for the running firmware build. */
void mpkg_loader_info_current(mapp_loader_info_t *info);

/* Read and validate a BITE header directly from the mounted FAT volume. */
mpkg_bite_status_t mpkg_validate_bite_file(const char *path, uint32_t file_size);

/* Ensure the destination directory for `kind` exists on the FAT volume. */
bool mpkg_ensure_dir(mpkg_kind_t kind);

typedef enum {
    MPKG_LOCAL_OK = 0,          /* installed, or an in-place copy matched */
    MPKG_LOCAL_MISSING,         /* no local artifact beside the catalogue */
    MPKG_LOCAL_MISMATCH,        /* local artifact failed size or digest */
    MPKG_LOCAL_BAD_BITE,        /* native artifact is incompatible */
    MPKG_LOCAL_RECOVER_ERROR,   /* stale stage/backup could not be repaired */
    MPKG_LOCAL_IO_ERROR,        /* destination directory could not be created */
    MPKG_LOCAL_COMMIT_BACKUP,   /* previous copy could not be moved aside */
    MPKG_LOCAL_COMMIT_REPLACE,  /* replace failed; previous copy restored */
    MPKG_LOCAL_COMMIT_ROLLBACK, /* replace failed and restore also failed */
    MPKG_LOCAL_COMMIT_CLEANUP,  /* installed; stale backup cleanup pending */
    MPKG_LOCAL_BAD_ARG,
} mpkg_local_result_t;

typedef struct {
    mpkg_local_result_t result;
    mpkg_bite_status_t bite;
    bool in_place;
    bool recovered_backup;
    uint32_t size;
    char path[MPKG_PATH_MAX];
    mpkg_swap_paths_t swap;
    uint8_t digest[SHA256_DIGEST_SIZE];
} mpkg_local_install_t;

/*
 * Install `pkg` from the SD catalogue artifact beside `catalog_path` on the
 * mounted FAT volume, or verify an already-installed copy in place. Any
 * interrupted transaction is repaired first. `MPKG_LOCAL_MISSING` and
 * `MPKG_LOCAL_MISMATCH` leave the destination untouched so callers can fall
 * back to an HTTPS fetch.
 */
mpkg_local_result_t mpkg_install_local_artifact(mpkg_local_install_t *out,
                                                const mpkg_package_t *pkg,
                                                const char *catalog_path);

typedef struct {
    mpkg_bite_status_t bite;
    mpkg_swap_result_t swap;
} mpkg_commit_artifact_result_t;

/*
 * Validate a staged artifact and swap it into place using the FAT-backed
 * context. On a failed BITE check or failed swap the staged file is removed;
 * any backup is left for recovery.
 */
mpkg_commit_artifact_result_t mpkg_commit_staged_artifact(const mpkg_package_t *pkg,
                                                          const mpkg_swap_paths_t *swap,
                                                          uint32_t size);
