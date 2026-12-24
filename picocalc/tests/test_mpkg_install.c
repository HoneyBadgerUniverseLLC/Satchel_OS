/*
 * test_mpkg_install.c — BITE pre-install checks and staged swap recovery.
 */

#include "core/mpkg_install.h"
#include "fat.h"
#include "test_sd.h"
#include "test_util.h"

#include <stdio.h>
#include <string.h>

static void put_u16(uint8_t *p, uint16_t value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void put_u32(uint8_t *p, uint32_t value) {
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
    p[2] = (uint8_t)(value >> 16);
    p[3] = (uint8_t)(value >> 24);
}

static void make_bite_header(uint8_t raw[MAPP_HEADER_SIZE], uint16_t version, uint32_t image_size) {
    memset(raw, 0, MAPP_HEADER_SIZE);
    memcpy(raw, "MAPP", 4);
    put_u16(raw + 4, version);
    put_u16(raw + 6, MAPP_KIND_THUMB);
    put_u32(raw + 8, version == 1 ? MAPP_HEADER_SIZE_V1 : MAPP_HEADER_SIZE);
    put_u32(raw + 12, image_size);
    put_u32(raw + 20, 0);
    memcpy(raw + 28, "demo", 4);
    if (version >= 2) {
        put_u32(raw + 60, MAPP_API_VERSION);
        raw[64] = 0;
        raw[65] = 0;
        raw[66] = 0;
        raw[67] = 255;
        raw[68] = 255;
        raw[69] = 255;
        put_u16(raw + 70, MAPP_ARCH_THUMB);
    }
}

typedef struct {
    const mpkg_swap_paths_t *names;
    bool has[3]; /* 0 path, 1 stage, 2 backup */
    int data[3];
    int rename_calls;
    int unlink_calls;
    uint32_t rename_fail_mask;
    uint32_t unlink_fail_mask;
} fake_fs_t;

static int _slot(fake_fs_t *fs, const char *path) {
    if (!fs || !fs->names || !path) return -1;
    if (strcmp(path, fs->names->path) == 0) return 0;
    if (strcmp(path, fs->names->stage) == 0) return 1;
    if (strcmp(path, fs->names->backup) == 0) return 2;
    return -1;
}

static bool fake_exists(void *ctx, const char *path) {
    fake_fs_t *fs = (fake_fs_t *)ctx;
    int slot = _slot(fs, path);
    return slot >= 0 && fs->has[slot];
}

static bool _call_fails(uint32_t mask, int call) {
    return call > 0 && call <= 32 && (mask & (1u << (unsigned)(call - 1))) != 0;
}

static int fake_rename(void *ctx, const char *from, const char *to) {
    fake_fs_t *fs = (fake_fs_t *)ctx;
    fs->rename_calls++;
    if (_call_fails(fs->rename_fail_mask, fs->rename_calls)) return -1;
    int src = _slot(fs, from);
    int dst = _slot(fs, to);
    if (src < 0 || dst < 0 || !fs->has[src] || fs->has[dst]) return -1;
    fs->has[dst] = true;
    fs->data[dst] = fs->data[src];
    fs->has[src] = false;
    fs->data[src] = 0;
    return 0;
}

static int fake_unlink(void *ctx, const char *path) {
    fake_fs_t *fs = (fake_fs_t *)ctx;
    fs->unlink_calls++;
    if (_call_fails(fs->unlink_fail_mask, fs->unlink_calls)) return -1;
    int slot = _slot(fs, path);
    if (slot < 0 || !fs->has[slot]) return -1;
    fs->has[slot] = false;
    fs->data[slot] = 0;
    return 0;
}

static const mpkg_fs_ops_t FAKE_OPS = {
    .exists = fake_exists,
    .rename = fake_rename,
    .unlink = fake_unlink,
};

static void fake_init(fake_fs_t *fs, const mpkg_swap_paths_t *paths, bool old_file, bool staged) {
    memset(fs, 0, sizeof *fs);
    fs->names = paths;
    if (old_file) {
        fs->has[0] = true;
        fs->data[0] = 1;
    }
    if (staged) {
        fs->has[1] = true;
        fs->data[1] = 2;
    }
}

static bool read_fat_file(const char *path, uint8_t *buf, size_t cap, uint32_t *out_len) {
    fat_file_t file;
    if (fat_open(path, &file) != FAT_OK) return false;
    if (file.size > cap) return false;
    uint32_t total = 0;
    for (;;) {
        int32_t n = fat_read(&file, buf + total, (uint32_t)(cap - total));
        if (n == FAT_ERR_EOF) break;
        if (n < 0) return false;
        if (n == 0) break;
        total += (uint32_t)n;
        if (total > cap) return false;
    }
    if (out_len) *out_len = total;
    return true;
}

static void check_fat_file(const char *path, const uint8_t *data, size_t len) {
    uint8_t buf[512];
    uint32_t got = 0;
    CHECK(len <= sizeof buf);
    CHECK(read_fat_file(path, buf, sizeof buf, &got));
    CHECK_EQ(got, (uint32_t)len);
    CHECK(memcmp(buf, data, len) == 0);
}

static void check_fat_missing(const char *path) {
    fat_file_t file;
    CHECK(fat_open(path, &file) != FAT_OK);
}

static void make_package(mpkg_package_t *pkg, const char *name, const char *version,
                         mpkg_kind_t kind, const char *file, const uint8_t *data, size_t len) {
    memset(pkg, 0, sizeof *pkg);
    snprintf(pkg->name, sizeof pkg->name, "%s", name);
    snprintf(pkg->version, sizeof pkg->version, "%s", version);
    snprintf(pkg->file, sizeof pkg->file, "%s", file);
    snprintf(pkg->url, sizeof pkg->url, "https://example.test/%s", file);
    pkg->kind = kind;
    pkg->size = (uint32_t)len;
    sha256_ctx_t hash;
    uint8_t digest[SHA256_DIGEST_SIZE];
    sha256_init(&hash);
    sha256_update(&hash, data, len);
    sha256_final(&hash, digest);
    sha256_hex(digest, pkg->sha256);
}

static void test_real_fat_local_install(void) {
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/HUB"), FAT_OK);
    static const uint8_t script[] = "echo hello\n";
    const size_t script_len = sizeof script - 1;
    CHECK_EQ(fat_create("/HUB/demo.bas", script, (uint32_t)script_len), FAT_OK);

    mpkg_package_t pkg;
    make_package(&pkg, "demo", "1.0.0", MPKG_KIND_SCRIPT, "demo.bas", script, script_len);
    mpkg_local_install_t res;
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_OK);
    CHECK(!res.in_place);
    CHECK(!res.recovered_backup);
    CHECK_EQ(res.size, script_len);
    CHECK_STR_EQ(res.path, "/bin/demo.bas");
    check_fat_file("/bin/demo.bas", script, script_len);
    check_fat_file("/HUB/demo.bas", script, script_len);
    check_fat_missing("/bin/demo.bas.tmp");
    check_fat_missing("/bin/demo.bas.bak");

    /* Replacing an installed copy moves the old file aside and cleans it up. */
    static const uint8_t upgrade[] = "echo hello v2\n";
    const size_t upgrade_len = sizeof upgrade - 1;
    CHECK_EQ(fat_unlink("/HUB/demo.bas"), FAT_OK);
    CHECK_EQ(fat_create("/HUB/demo.bas", upgrade, (uint32_t)upgrade_len), FAT_OK);
    make_package(&pkg, "demo", "2.0.0", MPKG_KIND_SCRIPT, "demo.bas", upgrade, upgrade_len);
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_OK);
    check_fat_file("/bin/demo.bas", upgrade, upgrade_len);
    check_fat_missing("/bin/demo.bas.tmp");
    check_fat_missing("/bin/demo.bas.bak");

    /* A catalogue artifact in the destination directory verifies in place. */
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/bin"), FAT_OK);
    CHECK_EQ(fat_create("/bin/demo.bas", script, (uint32_t)script_len), FAT_OK);
    make_package(&pkg, "demo", "1.0.0", MPKG_KIND_SCRIPT, "demo.bas", script, script_len);
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/bin/index.json"), MPKG_LOCAL_OK);
    CHECK(res.in_place);
    check_fat_file("/bin/demo.bas", script, script_len);
    check_fat_missing("/bin/demo.bas.tmp");
    check_fat_missing("/bin/demo.bas.bak");
}

static void test_real_fat_checksum_rejection(void) {
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/HUB"), FAT_OK);
    CHECK_EQ(fat_mkdir("/themes"), FAT_OK);
    static const uint8_t old_copy[] = "old theme bytes";
    static const uint8_t expected[] = "new theme data";
    static const uint8_t tampered[] = "new theme dat?";
    CHECK_EQ(fat_create("/themes/ocean.thm", old_copy, (uint32_t)sizeof old_copy - 1), FAT_OK);
    CHECK_EQ(fat_create("/HUB/ocean.thm", tampered, (uint32_t)sizeof tampered - 1), FAT_OK);

    mpkg_package_t pkg;
    make_package(&pkg, "ocean", "2.1", MPKG_KIND_THEME, "ocean.thm", expected, sizeof expected - 1);
    fat_usage_t before, after;
    CHECK_EQ(fat_get_usage(&before), FAT_OK);
    mpkg_local_install_t res;
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_MISMATCH);
    CHECK_EQ(fat_get_usage(&after), FAT_OK);
    CHECK_EQ(after.free_bytes, before.free_bytes);
    check_fat_file("/themes/ocean.thm", old_copy, sizeof old_copy - 1);
    check_fat_file("/HUB/ocean.thm", tampered, sizeof tampered - 1);
    check_fat_missing("/themes/ocean.thm.tmp");
    check_fat_missing("/themes/ocean.thm.bak");

    /* Rejection with no installed copy leaves no destination or staged file. */
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/HUB"), FAT_OK);
    CHECK_EQ(fat_mkdir("/themes"), FAT_OK);
    CHECK_EQ(fat_create("/HUB/ocean.thm", tampered, (uint32_t)sizeof tampered - 1), FAT_OK);
    CHECK_EQ(fat_get_usage(&before), FAT_OK);
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_MISMATCH);
    CHECK_EQ(fat_get_usage(&after), FAT_OK);
    CHECK_EQ(after.free_bytes, before.free_bytes);
    check_fat_missing("/themes/ocean.thm");
    check_fat_missing("/themes/ocean.thm.tmp");
    check_fat_missing("/themes/ocean.thm.bak");
}

static void test_real_fat_interrupted_recovery(void) {
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/HUB"), FAT_OK);
    CHECK_EQ(fat_mkdir("/themes"), FAT_OK);
    static const uint8_t old_copy[] = "old theme bytes";
    static const uint8_t stale[] = "partial staged";
    static const uint8_t replacement[] = "new theme bytes v2";
    CHECK_EQ(fat_create("/themes/demo.thm.bak", old_copy, (uint32_t)sizeof old_copy - 1), FAT_OK);
    CHECK_EQ(fat_create("/themes/demo.thm.tmp", stale, (uint32_t)sizeof stale - 1), FAT_OK);
    CHECK_EQ(fat_create("/HUB/demo.thm", replacement, (uint32_t)sizeof replacement - 1), FAT_OK);

    mpkg_package_t pkg;
    make_package(&pkg, "demo", "2.0.0", MPKG_KIND_THEME, "demo.thm", replacement,
                 sizeof replacement - 1);
    mpkg_local_install_t res;
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_OK);
    CHECK(res.recovered_backup);
    CHECK(!res.in_place);
    check_fat_file("/themes/demo.thm", replacement, sizeof replacement - 1);
    check_fat_missing("/themes/demo.thm.tmp");
    check_fat_missing("/themes/demo.thm.bak");

    /* Production FAT context restores a backup; NULL stays rejected. */
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/themes"), FAT_OK);
    CHECK_EQ(fat_create("/themes/demo.thm.bak", old_copy, (uint32_t)sizeof old_copy - 1), FAT_OK);
    CHECK_EQ(fat_create("/themes/demo.thm.tmp", stale, (uint32_t)sizeof stale - 1), FAT_OK);
    mpkg_swap_paths_t paths;
    CHECK(mpkg_swap_paths_init(&paths, "/themes/demo.thm"));
    CHECK_EQ(mpkg_recover_staged(mpkg_fat_fs_ops(), NULL, &paths), MPKG_RECOVER_ERROR);
    CHECK_EQ(mpkg_recover_staged(mpkg_fat_fs_ops(), mpkg_fat_fs_context(), &paths),
             MPKG_RECOVER_RESTORED_BACKUP);
    check_fat_file("/themes/demo.thm", old_copy, sizeof old_copy - 1);
    check_fat_missing("/themes/demo.thm.tmp");
    check_fat_missing("/themes/demo.thm.bak");
    CHECK_EQ(mpkg_commit_staged(mpkg_fat_fs_ops(), NULL, &paths), MPKG_SWAP_ERR_ARG);

    /* A completed install with stale backup and stage cleans both. */
    CHECK_EQ(fat_create("/themes/demo.thm.tmp", stale, (uint32_t)sizeof stale - 1), FAT_OK);
    CHECK_EQ(fat_create("/themes/demo.thm.bak", stale, (uint32_t)sizeof stale - 1), FAT_OK);
    CHECK_EQ(mpkg_recover_staged(mpkg_fat_fs_ops(), mpkg_fat_fs_context(), &paths),
             MPKG_RECOVER_CLEANED_BACKUP);
    check_fat_file("/themes/demo.thm", old_copy, sizeof old_copy - 1);
    check_fat_missing("/themes/demo.thm.tmp");
    check_fat_missing("/themes/demo.thm.bak");
}

static void test_real_fat_bite_install(void) {
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/HUB"), FAT_OK);
    uint8_t bite[MAPP_HEADER_SIZE + 64];
    make_bite_header(bite, 2, 64);
    memset(bite + MAPP_HEADER_SIZE, 0, 64);
    CHECK_EQ(fat_create("/HUB/demo.bite", bite, (uint32_t)sizeof bite), FAT_OK);

    mpkg_package_t pkg;
    make_package(&pkg, "demo", "1.0.0", MPKG_KIND_MAPP, "demo.bite", bite, sizeof bite);
    mpkg_local_install_t res;
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_OK);
    check_fat_file("/apps/demo.bite", bite, sizeof bite);
    check_fat_missing("/apps/demo.bite.tmp");
    check_fat_missing("/apps/demo.bite.bak");

    /* A digest-matching artifact with an incompatible ABI is still rejected. */
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK_EQ(fat_mkdir("/HUB"), FAT_OK);
    make_bite_header(bite, 2, 64);
    put_u32(bite + 60, MAPP_API_VERSION + 1);
    memset(bite + MAPP_HEADER_SIZE, 0, 64);
    CHECK_EQ(fat_create("/HUB/demo.bite", bite, (uint32_t)sizeof bite), FAT_OK);
    make_package(&pkg, "demo", "1.0.0", MPKG_KIND_MAPP, "demo.bite", bite, sizeof bite);
    CHECK_EQ(mpkg_install_local_artifact(&res, &pkg, "/HUB/index.json"), MPKG_LOCAL_BAD_BITE);
    CHECK_EQ(res.bite, MPKG_BITE_BAD_ABI);
    check_fat_missing("/apps/demo.bite");
    check_fat_missing("/apps/demo.bite.tmp");
    check_fat_missing("/apps/demo.bite.bak");
}

void test_mpkg_install(void) {
    static const mapp_loader_info_t loader = {
        .firmware_version = MAPP_VERSION_PACK(2, 7, 0),
        .capabilities = MAPP_CAP_DISPLAY | MAPP_CAP_FILES | MAPP_CAP_KEYS | MAPP_CAP_TIMER |
                        MAPP_CAP_GFX | MAPP_CAP_AUDIO | MAPP_CAP_AUDIO_MIXER | MAPP_CAP_YIELD,
        .arena_bytes = MAPP_IMAGE_ARENA_MAX,
        .target_arch = MAPP_ARCH_THUMB,
    };

    /* ---- BITE header compatibility ----------------------------------- */
    uint8_t hdr[MAPP_HEADER_SIZE];
    make_bite_header(hdr, 2, 64);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_OK);
    CHECK(strlen(mpkg_bite_status_text(MPKG_BITE_OK)) > 0);

    make_bite_header(hdr, 1, 64);
    CHECK_EQ(mpkg_validate_bite_header(hdr, MAPP_HEADER_SIZE_V1, MAPP_HEADER_SIZE_V1 + 64, &loader),
             MPKG_BITE_OK);

    CHECK_EQ(
        mpkg_validate_bite_header(hdr, MAPP_HEADER_SIZE_V1 - 1, MAPP_HEADER_SIZE_V1 + 64, &loader),
        MPKG_BITE_SHORT);
    make_bite_header(hdr, 2, 64);
    CHECK_EQ(mpkg_validate_bite_header(hdr, 64, MAPP_HEADER_SIZE + 64, &loader), MPKG_BITE_SHORT);
    CHECK_EQ(mpkg_validate_bite_header(NULL, sizeof hdr, 192, &loader), MPKG_BITE_BAD_ARG);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, 192, NULL), MPKG_BITE_BAD_ARG);

    make_bite_header(hdr, 2, 64);
    hdr[0] = 'X';
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_MAGIC);

    make_bite_header(hdr, 2, 64);
    put_u16(hdr + 4, 3);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_VERSION);

    make_bite_header(hdr, 2, 64);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 63, &loader),
             MPKG_BITE_BAD_LAYOUT);

    make_bite_header(hdr, 2, 64);
    put_u32(hdr + 60, MAPP_API_VERSION + 1);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_ABI);

    make_bite_header(hdr, 2, 64);
    hdr[64] = 2;
    hdr[65] = 8;
    hdr[66] = 0;
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_FIRMWARE);

    make_bite_header(hdr, 2, 64);
    hdr[67] = 2;
    hdr[68] = 7;
    hdr[69] = 0;
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_FIRMWARE);

    make_bite_header(hdr, 2, 64);
    put_u16(hdr + 70, 99);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_ARCH);

    make_bite_header(hdr, 2, 64);
    put_u32(hdr + 72, MAPP_CAP_NETWORK);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_CAPABILITIES);

    make_bite_header(hdr, 2, 64);
    put_u32(hdr + 76, MAPP_IMAGE_ARENA_MAX + 1);
    CHECK_EQ(mpkg_validate_bite_header(hdr, sizeof hdr, MAPP_HEADER_SIZE + 64, &loader),
             MPKG_BITE_BAD_MEMORY);

    /* ---- Staged swap and interruption recovery ----------------------- */
    mpkg_swap_paths_t paths;
    CHECK(mpkg_swap_paths_init(&paths, "/apps/demo.bite"));
    CHECK_STR_EQ(paths.path, "/apps/demo.bite");
    CHECK_STR_EQ(paths.stage, "/apps/demo.bite.tmp");
    CHECK_STR_EQ(paths.backup, "/apps/demo.bite.bak");
    CHECK(!mpkg_swap_paths_init(&paths, ""));
    CHECK(!mpkg_swap_paths_init(NULL, "/apps/demo.bite"));
    char long_path[MPKG_PATH_MAX + 8];
    long_path[0] = '/';
    memset(long_path + 1, 'a', 75);
    long_path[76] = '\0';
    CHECK(!mpkg_swap_paths_init(&paths, long_path));
    CHECK(mpkg_swap_paths_init(&paths, "/apps/demo.bite"));

    fake_fs_t fs;
    fake_init(&fs, &paths, false, true);
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_OK);
    CHECK(fs.has[0] && fs.data[0] == 2 && !fs.has[1] && !fs.has[2]);

    fake_init(&fs, &paths, true, true);
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_OK);
    CHECK(fs.has[0] && fs.data[0] == 2 && !fs.has[1] && !fs.has[2]);

    fake_init(&fs, &paths, true, true);
    fs.rename_fail_mask = 1u << 0;
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_ERR_BACKUP);
    CHECK(fs.has[0] && fs.data[0] == 1 && fs.has[1] && !fs.has[2]);

    fake_init(&fs, &paths, true, true);
    fs.rename_fail_mask = 1u << 1;
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_ERR_REPLACE);
    CHECK(fs.has[0] && fs.data[0] == 1 && fs.has[1] && !fs.has[2]);

    fake_init(&fs, &paths, true, true);
    fs.rename_fail_mask = (1u << 1) | (1u << 2);
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_ERR_ROLLBACK);
    CHECK(!fs.has[0] && fs.has[1] && fs.has[2] && fs.data[2] == 1);
    fs.rename_fail_mask = 0;
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_RESTORED_BACKUP);
    CHECK(fs.has[0] && fs.data[0] == 1 && !fs.has[1] && !fs.has[2]);

    fake_init(&fs, &paths, true, true);
    fs.unlink_fail_mask = 1u << 0;
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_ERR_CLEANUP);
    CHECK(fs.has[0] && fs.data[0] == 2 && !fs.has[1] && fs.has[2] && fs.data[2] == 1);
    fs.unlink_fail_mask = 0;
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_CLEANED_BACKUP);
    CHECK(fs.has[0] && fs.data[0] == 2 && !fs.has[2]);

    fake_init(&fs, &paths, false, true);
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_CLEANED_STAGE);
    CHECK(!fs.has[1]);

    fake_init(&fs, &paths, true, false);
    fs.has[2] = true;
    fs.data[2] = 3;
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_CLEANED_BACKUP);
    CHECK(fs.has[0] && fs.data[0] == 1 && !fs.has[2]);

    fake_init(&fs, &paths, true, true);
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_CLEANED_STAGE);
    CHECK(fs.has[0] && fs.data[0] == 1 && !fs.has[1]);

    fake_init(&fs, &paths, false, false);
    fs.has[2] = true;
    fs.data[2] = 1;
    fs.has[1] = true;
    fs.data[1] = 2;
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_RESTORED_BACKUP);
    CHECK(fs.has[0] && fs.data[0] == 1 && !fs.has[1] && !fs.has[2]);

    fake_init(&fs, &paths, false, false);
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_NONE);

    fake_init(&fs, &paths, false, true);
    fs.unlink_fail_mask = 1u << 0;
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, &paths), MPKG_RECOVER_ERROR);

    fake_init(&fs, &paths, false, false);
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, &paths), MPKG_SWAP_ERR_ARG);
    CHECK_EQ(mpkg_commit_staged(NULL, &fs, &paths), MPKG_SWAP_ERR_ARG);
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, NULL, &paths), MPKG_SWAP_ERR_ARG);
    CHECK_EQ(mpkg_commit_staged(&FAKE_OPS, &fs, NULL), MPKG_SWAP_ERR_ARG);
    mpkg_fs_ops_t partial = FAKE_OPS;
    partial.rename = NULL;
    CHECK_EQ(mpkg_commit_staged(&partial, &fs, &paths), MPKG_SWAP_ERR_ARG);
    CHECK_EQ(mpkg_recover_staged(&FAKE_OPS, &fs, NULL), MPKG_RECOVER_ERROR);
    CHECK_EQ(mpkg_recover_staged(NULL, &fs, &paths), MPKG_RECOVER_ERROR);

    test_real_fat_local_install();
    test_real_fat_checksum_rejection();
    test_real_fat_interrupted_recovery();
    test_real_fat_bite_install();
}
