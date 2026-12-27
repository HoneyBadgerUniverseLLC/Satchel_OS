/*
 * apps/app_mpkg.c — mpkg, the Satchel/OS package manager.
 *
 * Fetches a JSON repository index over certificate-verified HTTPS, verifies
 * each artifact against its SHA-256 digest, and installs it onto the SD card:
 *
 *   kind=mapp   -> /apps
 *   kind=theme  -> /themes
 *   kind=script -> /bin
 *
 * The whole implementation is compiled only for Wi-Fi builds. RP2040 and
 * plain Pico 2 images keep a ~100-byte stub so the command still answers with
 * a clear explanation, and no TLS, JSON, or download code is linked in.
 */

#include "apps.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "apps/app_internal.h"
#include "core/filehash.h"
#include "core/json.h"
#include "core/mapp_image.h"
#include "core/mpkg.h"
#include "core/mpkg_install.h"
#include "core/sha256.h"
#include "syscall.h"
#include "ui/ui.h"

#if defined(PICO_CYW43_SUPPORTED)

#include "net.h"

#define MPKG_INDEX_PATH  "/apps/repo.json"
#define MPKG_STATE_PATH  "/apps/.mpkg-state.json"
#define MPKG_CONFIG_PATH "/MPKG.CFG"
#define MPKG_CA_PATH     "/CA.CRT"

/* The Pico 2 W image has roughly 40 KiB of heap after lwIP and mbedTLS.
   Everything here is allocated per command and released afterwards. */
#define MPKG_ARENA_BYTES   (10u * 1024u)
#define MPKG_TEXT_BYTES    (8u * 1024u)
#define MPKG_CA_BYTES      (4u * 1024u)
#define MPKG_HTTP_TIMEOUT  20000

/* Configured at build time; `mpkg repo` can override it on the card. */
#ifndef PICOOS_MPKG_REPO
#define PICOOS_MPKG_REPO ""
#endif

typedef struct {
    json_arena_t arena;
    char *arena_buf;
    mpkg_index_t index;
    mpkg_state_t state;
    char catalog[MPKG_CATALOG_MAX];
    bool index_loaded;
} mpkg_ctx_t;

typedef struct {
    bool force;
    bool local_only;
    bool assume_trust;
} mpkg_install_opts_t;

typedef struct {
    char repo[MPKG_URL_MAX];
    char catalog[MPKG_CATALOG_MAX];
} mpkg_config_t;

typedef struct {
    bool tls;
    char host[96];
    char path[160];
    uint16_t port;
} mpkg_url_t;

/* ------------------------------------------------------------------ */
/* URL and transport                                                    */
/* ------------------------------------------------------------------ */

static bool mpkg_parse_url(const char *url, mpkg_url_t *out) {
    if (!url || !out) return false;
    memset(out, 0, sizeof *out);

    const char *rest;
    if (!strncmp(url, "https://", 8)) {
        out->tls = true;
        out->port = 443;
        rest = url + 8;
    } else if (!strncmp(url, "http://", 7)) {
        out->port = 80;
        rest = url + 7;
    } else {
        return false;
    }

    const char *slash = strchr(rest, '/');
    size_t host_len = slash ? (size_t)(slash - rest) : strlen(rest);
    if (host_len == 0 || host_len >= sizeof out->host) return false;
    memcpy(out->host, rest, host_len);
    out->host[host_len] = '\0';

    char *colon = strrchr(out->host, ':');
    if (colon) {
        char *end = NULL;
        unsigned long parsed = strtoul(colon + 1, &end, 10);
        if (end == colon + 1 || *end != '\0' || parsed == 0 || parsed > 65535) return false;
        out->port = (uint16_t)parsed;
        *colon = '\0';
    }
    if (!out->host[0]) return false;

    const char *path = (slash && slash[1]) ? slash : "/";
    if (strlen(path) >= sizeof out->path) return false;
    strcpy(out->path, path);
    return true;
}

/* Fetch a URL body into `buf`. Returns body length or -1.
   The CA certificate is read per fetch so it never occupies static RAM. */
static int mpkg_fetch(const char *url, char *buf, size_t cap) {
    mpkg_url_t parsed;
    if (!mpkg_parse_url(url, &parsed)) {
        ui_error("mpkg", "invalid repository URL");
        return -1;
    }
    if (!parsed.tls) {
        ui_error("mpkg", "refusing plain HTTP; use an https:// URL");
        return -1;
    }
    if (!sys_rtc_is_set()) {
        ui_error("mpkg", "set the clock first (run 'date' or 'ntp')");
        return -1;
    }

    char *ca = malloc(MPKG_CA_BYTES + 1);
    if (!ca) {
        ui_error("mpkg", "out of memory for the CA certificate");
        return -1;
    }
    int ca_len = sys_fread(MPKG_CA_PATH, ca, MPKG_CA_BYTES);
    if (ca_len <= 0) {
        free(ca);
        ui_error("mpkg", "HTTPS needs a PEM CA certificate at /CA.CRT");
        return -1;
    }
    ca[ca_len] = '\0';
    int result = net_https_get(parsed.host, parsed.port, parsed.path,
                               ca, (size_t)ca_len, buf, cap, MPKG_HTTP_TIMEOUT);
    free(ca);
    return result;
}

/* Artifact sink: hashes and writes each chunk straight to the card, so a
   download never has to fit in RAM. */
typedef struct {
    const char *path;
    sha256_ctx_t hash;
    uint32_t written;
    uint32_t expected; /* 0 when the index did not declare a size */
} mpkg_sink_t;

static int mpkg_sink_write(void *ctx, const uint8_t *data, size_t len) {
    mpkg_sink_t *sink = (mpkg_sink_t *)ctx;
    if (!sink || !len) return 0;
    if (sink->expected && sink->written + len > sink->expected) return -1;
    if (fat_append(sink->path, data, (uint32_t)len) != FAT_OK) return -1;
    sha256_update(&sink->hash, data, len);
    sink->written += (uint32_t)len;
    return 0;
}

/* Stream a URL into `path`. Returns the number of bytes written or -1. */
static int mpkg_fetch_to_file(const char *url, const char *path, uint32_t expected,
                              uint8_t out_digest[SHA256_DIGEST_SIZE]) {
    mpkg_url_t parsed;
    if (!mpkg_parse_url(url, &parsed)) {
        ui_error("mpkg", "invalid package URL");
        return -1;
    }
    if (!parsed.tls) {
        ui_error("mpkg", "refusing plain HTTP; use an https:// URL");
        return -1;
    }
    if (!sys_rtc_is_set()) {
        ui_error("mpkg", "set the clock first (run 'date' or 'ntp')");
        return -1;
    }

    char *ca = malloc(MPKG_CA_BYTES + 1);
    if (!ca) {
        ui_error("mpkg", "out of memory for the CA certificate");
        return -1;
    }
    int ca_len = sys_fread(MPKG_CA_PATH, ca, MPKG_CA_BYTES);
    if (ca_len <= 0) {
        free(ca);
        ui_error("mpkg", "HTTPS needs a PEM CA certificate at /CA.CRT");
        return -1;
    }
    ca[ca_len] = '\0';

    (void)fat_unlink(path); /* discard any stale copy before downloading */
    mpkg_sink_t sink = { .path = path, .expected = expected };
    sha256_init(&sink.hash);

    int len = net_https_get_stream(parsed.host, parsed.port, parsed.path,
                                   ca, (size_t)ca_len, mpkg_sink_write, &sink,
                                   MPKG_HTTP_TIMEOUT);
    free(ca);

    if (len < 0 || (uint32_t)len != sink.written) {
        (void)fat_unlink(path);
        return -1;
    }
    sha256_final(&sink.hash, out_digest);
    return len;
}

/* Hash a file from the card without loading it into RAM. */
static bool mpkg_hash_file(const char *path, uint8_t out_digest[SHA256_DIGEST_SIZE],
                           uint32_t *out_size) {
    fat_file_t file;
    if (fat_open(path, &file) != FAT_OK) return false;
    return filehash_fat_file(&file, out_digest, out_size);
}

/* ------------------------------------------------------------------ */
/* Repository configuration                                             */
/* ------------------------------------------------------------------ */

static void mpkg_config_load(mpkg_config_t *cfg) {
    memset(cfg, 0, sizeof *cfg);
    copy_cstr(cfg->repo, sizeof cfg->repo, PICOOS_MPKG_REPO);
    copy_cstr(cfg->catalog, sizeof cfg->catalog, MPKG_INDEX_PATH);
    char raw[768];
    int n = sys_fread(MPKG_CONFIG_PATH, raw, sizeof raw - 1);
    if (n <= 0) return;
    raw[n] = '\0';
    for (char *line = raw; line && *line;) {
        char *next = strchr(line, '\n');
        if (next) *next++ = '\0';
        char *s = (char *)skip_ws(line);
        if (!*s || *s == '#') { line = next; continue; }
        char *eq = strchr(s, '=');
        if (eq) {
            *eq++ = '\0';
            rtrim_in_place(s);
            char *value = (char *)skip_ws(eq);
            rtrim_in_place(value);
            if (ci_eq(s, "repo")) copy_cstr(cfg->repo, sizeof cfg->repo, value);
            else if (ci_eq(s, "catalog")) copy_cstr(cfg->catalog, sizeof cfg->catalog, value);
        }
        line = next;
    }
}

static bool mpkg_config_save(const mpkg_config_t *cfg) {
    char buf[512];
    int n = snprintf(buf, sizeof buf,
                     "# Satchel/OS mpkg configuration\nREPO=%s\nCATALOG=%s\n",
                     cfg->repo, cfg->catalog);
    if (n < 0 || (size_t)n >= sizeof buf) return false;
    return sys_fwrite(MPKG_CONFIG_PATH, buf, (uint32_t)n) >= 0;
}

static void mpkg_repo_url(char *out, size_t cap) {
    mpkg_config_t cfg;
    mpkg_config_load(&cfg);
    copy_cstr(out, cap, cfg.repo);
}

static void mpkg_catalog_path(char *out, size_t cap) {
    mpkg_config_t cfg;
    mpkg_config_load(&cfg);
    if (!mpkg_catalog_path_is_safe(cfg.catalog)) copy_cstr(out, cap, MPKG_INDEX_PATH);
    else copy_cstr(out, cap, cfg.catalog);
}

static bool mpkg_save_repo(const char *url) {
    mpkg_config_t cfg;
    mpkg_config_load(&cfg);
    copy_cstr(cfg.repo, sizeof cfg.repo, url);
    return mpkg_config_save(&cfg);
}

static bool mpkg_save_catalog(const char *path) {
    mpkg_config_t cfg;
    mpkg_config_load(&cfg);
    copy_cstr(cfg.catalog, sizeof cfg.catalog, path);
    return mpkg_config_save(&cfg);
}

/* ------------------------------------------------------------------ */
/* Context loading                                                      */
/* ------------------------------------------------------------------ */

static void mpkg_ctx_free(mpkg_ctx_t *ctx) {
    free(ctx->arena_buf);
    ctx->arena_buf = NULL;
    free(ctx);
}

static mpkg_ctx_t *mpkg_ctx_new(void) {
    mpkg_ctx_t *ctx = calloc(1, sizeof *ctx);
    if (!ctx) return NULL;
    ctx->arena_buf = malloc(MPKG_ARENA_BYTES);
    if (!ctx->arena_buf) {
        free(ctx);
        return NULL;
    }
    json_arena_init(&ctx->arena, ctx->arena_buf, MPKG_ARENA_BYTES);
    mpkg_state_load(&ctx->state, NULL, NULL, 0);
    return ctx;
}

static bool mpkg_load_state(mpkg_ctx_t *ctx) {
    char *text = malloc(MPKG_TEXT_BYTES);
    if (!text) return false;
    int n = sys_fread(MPKG_STATE_PATH, text, MPKG_TEXT_BYTES - 1);
    bool ok = true;
    if (n > 0) {
        text[n] = '\0';
        ok = mpkg_state_load(&ctx->state, &ctx->arena, text, (size_t)n);
    } else {
        mpkg_state_load(&ctx->state, NULL, NULL, 0);
    }
    free(text);
    return ok;
}

static bool mpkg_save_state(mpkg_ctx_t *ctx) {
    char *text = malloc(MPKG_TEXT_BYTES);
    if (!text) return false;
    int n = mpkg_state_serialize(&ctx->state, text, MPKG_TEXT_BYTES);
    bool ok = n > 0 && sys_fwrite(MPKG_STATE_PATH, text, (uint32_t)n) >= 0;
    free(text);
    return ok;
}

static bool mpkg_load_index(mpkg_ctx_t *ctx) {
    if (ctx->index_loaded) return true;
    mpkg_catalog_path(ctx->catalog, sizeof ctx->catalog);
    char *text = malloc(MPKG_TEXT_BYTES);
    if (!text) return false;
    int n = sys_fread(ctx->catalog, text, MPKG_TEXT_BYTES - 1);
    if (n <= 0) {
        free(text);
        return false;
    }
    text[n] = '\0';
    json_arena_init(&ctx->arena, ctx->arena_buf, MPKG_ARENA_BYTES);
    ctx->index_loaded = mpkg_index_load(&ctx->index, &ctx->arena, text, (size_t)n);
    free(text);
    return ctx->index_loaded;
}

/* ------------------------------------------------------------------ */
/* Install / remove                                                     */
/* ------------------------------------------------------------------ */

static bool mpkg_path_exists(const char *path) {
    fat_file_t file;
    return fat_open(path, &file) == FAT_OK;
}

static bool mpkg_confirm_trust(const mpkg_package_t *pkg) {
    ui_warn("Native BITE runs with firmware privileges");
    if (pkg->publisher[0])
        ui_printf(UI_MUTED, "publisher (self-declared): %s\n", pkg->publisher);
    if (pkg->source[0])
        ui_printf(UI_MUTED, "source (self-declared): %s\n", pkg->source);
    ui_printf(UI_MUTED, "sha256: %s\n", pkg->sha256);
    char answer[8];
    int n = app_read_line("Trust and install this BITE? [y/N] ", answer, sizeof answer);
    return n > 0 && (answer[0] == 'y' || answer[0] == 'Y');
}

#define MPKG_INSTALL_OK 0
#define MPKG_INSTALL_DECLINED 1
#define MPKG_INSTALL_FAILED (-1)

static int mpkg_install_one(mpkg_ctx_t *ctx, const mpkg_package_t *pkg,
                            const mpkg_install_opts_t *opts) {
    char path[MPKG_PATH_MAX];
    if (!mpkg_package_path(pkg, path, sizeof path)) {
        ui_error("mpkg", "package has an unusable file name");
        return MPKG_INSTALL_FAILED;
    }

    mpkg_swap_paths_t swap;
    if (!mpkg_swap_paths_init(&swap, path)) {
        ui_error("mpkg", "package path is too long");
        return MPKG_INSTALL_FAILED;
    }

    const mpkg_installed_t *installed = mpkg_state_find(&ctx->state, pkg->name);
    if (installed && !opts->force) {
        int ordering = 0;
        if (mpkg_version_compare(pkg->version, installed->version, &ordering) &&
            ordering == 0) {
            char line[96];
            snprintf(line, sizeof line, "%s %s already installed", pkg->name, pkg->version);
            ui_line(UI_MUTED, line);
            return MPKG_INSTALL_OK;
        }
    }

    if (pkg->kind == MPKG_KIND_MAPP && !opts->assume_trust && !mpkg_confirm_trust(pkg)) {
        ui_line(UI_MUTED, "cancelled; nothing installed");
        return MPKG_INSTALL_DECLINED;
    }

    char local_probe[MPKG_PATH_MAX];
    bool local_present = mpkg_local_artifact_path(ctx->catalog, pkg, local_probe, sizeof local_probe) &&
                         mpkg_path_exists(local_probe);
    bool installed_copy = local_present && installed && ci_eq(local_probe, path);
    if (local_present && strcmp(local_probe, path) != 0)
        ui_line(UI_TEXT, "Copying from the SD catalogue...");

    mpkg_local_install_t local;
    mpkg_local_result_t local_result = mpkg_install_local_artifact(&local, pkg, ctx->catalog);
    if (local.recovered_backup)
        ui_line(UI_WARNING, "restored the previous copy after an interrupted install");

    bool in_place = false;
    uint32_t len = 0;

    if (local_result == MPKG_LOCAL_RECOVER_ERROR) {
        ui_error("mpkg", "could not recover an interrupted install");
        return MPKG_INSTALL_FAILED;
    }
    if (local_result == MPKG_LOCAL_BAD_ARG) {
        ui_error("mpkg", "package path is too long");
        return MPKG_INSTALL_FAILED;
    }
    if (local_result == MPKG_LOCAL_IO_ERROR) {
        ui_error("mpkg", "cannot create the destination directory");
        return MPKG_INSTALL_FAILED;
    }
    if (local_result == MPKG_LOCAL_BAD_BITE) {
        ui_error("mpkg", mpkg_bite_status_text(local.bite));
        ui_line(UI_MUTED, "incompatible BITE was not installed");
        return MPKG_INSTALL_FAILED;
    }
    if (local_result == MPKG_LOCAL_COMMIT_BACKUP) {
        ui_error("mpkg", "could not replace the previous package");
        return MPKG_INSTALL_FAILED;
    }
    if (local_result == MPKG_LOCAL_COMMIT_REPLACE) {
        ui_error("mpkg", "install failed; previous package restored");
        return MPKG_INSTALL_FAILED;
    }
    if (local_result == MPKG_LOCAL_COMMIT_ROLLBACK) {
        ui_error("mpkg", "install failed and rollback failed; backup remains");
        return MPKG_INSTALL_FAILED;
    }

    if (local_result == MPKG_LOCAL_OK || local_result == MPKG_LOCAL_COMMIT_CLEANUP) {
        if (local_result == MPKG_LOCAL_COMMIT_CLEANUP)
            ui_line(UI_WARNING, "installed; stale backup will be cleaned next time");
        else if (local.in_place)
            ui_line(UI_MUTED, "SD copy already matches the catalogue");
        in_place = local.in_place && local_result == MPKG_LOCAL_OK;
        len = local.size;
    } else {
        bool local_mismatch = local_result == MPKG_LOCAL_MISMATCH;
        if (local_mismatch) {
            if (opts->local_only) {
                ui_error("mpkg", "local copy does not match the catalogue");
                return MPKG_INSTALL_FAILED;
            }
            if (installed_copy)
                ui_line(UI_MUTED, "Installed copy differs; fetching catalogue version");
            else
                ui_line(UI_WARNING, "local copy did not verify; trying HTTPS");
        }
        if (opts->local_only) {
            ui_error("mpkg", "no local package next to the catalogue");
            return MPKG_INSTALL_FAILED;
        }
        if (!net_is_connected()) {
            ui_error("mpkg", "not connected to Wi-Fi and no local package");
            return MPKG_INSTALL_FAILED;
        }
        char line[128];
        snprintf(line, sizeof line, "Fetching %s %s...", pkg->name, pkg->version);
        ui_line(UI_TEXT, line);
        uint8_t digest[SHA256_DIGEST_SIZE];
        int fetched = mpkg_fetch_to_file(pkg->url, local.swap.stage, pkg->size, digest);
        if (fetched < 0) {
            ui_error("mpkg", "download failed or size mismatch");
            return MPKG_INSTALL_FAILED;
        }
        if ((uint32_t)fetched != pkg->size) {
            (void)fat_unlink(local.swap.stage);
            ui_error("mpkg", "downloaded size does not match the index");
            return MPKG_INSTALL_FAILED;
        }
        if (!sha256_hex_equal(pkg->sha256, digest)) {
            (void)fat_unlink(local.swap.stage);
            char actual[SHA256_HEX_SIZE];
            sha256_hex(digest, actual);
            ui_error("mpkg", "SHA-256 mismatch; nothing installed");
            ui_line(UI_MUTED, actual);
            return MPKG_INSTALL_FAILED;
        }
        mpkg_commit_artifact_result_t commit =
            mpkg_commit_staged_artifact(pkg, &local.swap, (uint32_t)fetched);
        if (commit.bite != MPKG_BITE_OK) {
            ui_error("mpkg", mpkg_bite_status_text(commit.bite));
            ui_line(UI_MUTED, "incompatible BITE was not installed");
            return MPKG_INSTALL_FAILED;
        }
        if (commit.swap == MPKG_SWAP_ERR_CLEANUP) {
            ui_line(UI_WARNING, "installed; stale backup will be cleaned next time");
        } else if (commit.swap != MPKG_SWAP_OK) {
            ui_error("mpkg", commit.swap == MPKG_SWAP_ERR_BACKUP
                                 ? "could not replace the previous package"
                                 : commit.swap == MPKG_SWAP_ERR_ROLLBACK
                                       ? "install failed and rollback failed; backup remains"
                                       : "install failed; previous package restored");
            return MPKG_INSTALL_FAILED;
        }
        len = (uint32_t)fetched;
    }

    if (!mpkg_state_record(&ctx->state, pkg, path)) {
        ui_error("mpkg", "install state is full");
        return MPKG_INSTALL_FAILED;
    }
    if (!mpkg_save_state(ctx)) {
        ui_error("mpkg", "installed, but the install state could not be saved");
        return MPKG_INSTALL_FAILED;
    }

    char line[128];
    if (in_place) {
        snprintf(line, sizeof line, "Verified %.16s %.12s -> %.40s (%lu bytes)",
                 pkg->name, pkg->version, path, (unsigned long)len);
    } else {
        snprintf(line, sizeof line, "Installed %.16s %.12s -> %.40s (%lu bytes)",
                 pkg->name, pkg->version, path, (unsigned long)len);
    }
    ui_ok(line);
    return MPKG_INSTALL_OK;
}

static int mpkg_remove_one(mpkg_ctx_t *ctx, const char *name) {
    const mpkg_installed_t *entry = mpkg_state_find(&ctx->state, name);
    if (!entry) {
        ui_error("mpkg", "package is not installed");
        return -1;
    }
    char path[MPKG_PATH_MAX];
    copy_cstr(path, sizeof path, entry->path);
    mpkg_swap_paths_t swap;
    if (mpkg_swap_paths_init(&swap, path)) {
        mpkg_recover_result_t recovered =
            mpkg_recover_staged(mpkg_fat_fs_ops(), mpkg_fat_fs_context(), &swap);
        if (recovered == MPKG_RECOVER_ERROR) {
            ui_error("mpkg", "could not recover an interrupted install");
            return -1;
        }
    }
    if (fat_unlink(path) != FAT_OK) {
        ui_error("mpkg", "could not delete the installed file");
        return -1;
    }
    mpkg_state_remove(&ctx->state, name);
    if (!mpkg_save_state(ctx)) {
        ui_error("mpkg", "removed, but the install state could not be saved");
        return -1;
    }
    char line[96];
    snprintf(line, sizeof line, "Removed %s", name);
    ui_ok(line);
    return 0;
}

/* ------------------------------------------------------------------ */
/* Commands                                                             */
/* ------------------------------------------------------------------ */

static void mpkg_print_usage(void) {
    ui_title("mpkg");
    ui_line(UI_MUTED, "  mpkg update             refresh the online repository index");
    ui_line(UI_MUTED, "  mpkg catalog [PATH]     show or select a local SD catalogue");
    ui_line(UI_MUTED, "  mpkg list [text]        search available packages");
    ui_line(UI_MUTED, "  mpkg installed          packages on this card");
    ui_line(UI_MUTED, "  mpkg info NAME          package details and compatibility");
    ui_line(UI_MUTED, "  mpkg install NAME [--local|--trust|--force]");
    ui_line(UI_MUTED, "  mpkg upgrade [NAME|--all] [--local|--trust]");
    ui_line(UI_MUTED, "  mpkg remove NAME        delete an installed package");
    ui_line(UI_MUTED, "  mpkg verify             re-check installed files");
    ui_line(UI_MUTED, "  mpkg repo [URL]         show or set the index URL");
}

static void mpkg_cmd_repo(const char *arg) {
    const char *value = skip_ws(arg);
    if (!*value) {
        char url[MPKG_URL_MAX];
        mpkg_repo_url(url, sizeof url);
        if (*url) ui_line(UI_TEXT, url);
        else ui_line(UI_MUTED, "(no repository configured; mpkg repo URL)");
        return;
    }
    if (!mpkg_save_repo(value)) {
        ui_error("mpkg", "could not write /MPKG.CFG");
        return;
    }
    ui_ok("repository saved");
}

static void mpkg_cmd_update(void) {
    char url[MPKG_URL_MAX];
    mpkg_repo_url(url, sizeof url);
    if (!*url) {
        ui_error("mpkg", "set a repository first: mpkg repo https://host/index.json");
        return;
    }
    if (!net_is_connected()) {
        ui_error("mpkg", "not connected to Wi-Fi");
        return;
    }

    char *body = malloc(MPKG_TEXT_BYTES);
    if (!body) {
        ui_error("mpkg", "out of memory");
        return;
    }
    ui_line(UI_TEXT, "Downloading repository index...");
    int len = mpkg_fetch(url, body, MPKG_TEXT_BYTES);
    if (len < 0) {
        free(body);
        ui_error("mpkg", "index download failed");
        ui_line(UI_MUTED, "index must be under 8 KiB and the card needs room");
        return;
    }

    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) {
        free(body);
        ui_error("mpkg", "out of memory");
        return;
    }
    if (!mpkg_index_load(&ctx->index, &ctx->arena, body, (size_t)len)) {
        free(body);
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "repository index rejected");
        ui_line(UI_MUTED, json_last_error());
        return;
    }
    (void)mpkg_ensure_dir(MPKG_KIND_MAPP);
    if (sys_fwrite(MPKG_INDEX_PATH, body, (uint32_t)len) < 0) {
        free(body);
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "could not cache the index on the SD card");
        return;
    }
    free(body);
    if (!mpkg_save_catalog(MPKG_INDEX_PATH))
        ui_line(UI_WARNING, "index cached; could not update /MPKG.CFG");

    char line[96];
    snprintf(line, sizeof line, "%s: %u package(s)", ctx->index.name,
             (unsigned)ctx->index.count);
    ui_ok(line);
    if (ctx->index.rejected) {
        snprintf(line, sizeof line, "%u entr(ies) skipped as invalid",
                 (unsigned)ctx->index.rejected);
        ui_line(UI_WARNING, line);
    }
    mpkg_ctx_free(ctx);
}

static void mpkg_catalog_report(mpkg_ctx_t *ctx) {
    char line[96];
    snprintf(line, sizeof line, "%s: %u package(s)", ctx->index.name,
             (unsigned)ctx->index.count);
    ui_ok(line);
    ui_label_value("catalogue", ctx->catalog);
    if (ctx->index.rejected) {
        snprintf(line, sizeof line, "%u entr(ies) skipped as invalid",
                 (unsigned)ctx->index.rejected);
        ui_line(UI_WARNING, line);
    }
    unsigned local = 0;
    for (size_t i = 0; i < ctx->index.count; i++) {
        char artifact[MPKG_PATH_MAX];
        if (mpkg_local_artifact_path(ctx->catalog, &ctx->index.packages[i], artifact,
                                     sizeof artifact) &&
            mpkg_path_exists(artifact))
            local++;
    }
    snprintf(line, sizeof line, "%u local artifact(s) beside the catalogue", local);
    ui_line(UI_MUTED, line);
}

static void mpkg_cmd_catalog(const char *arg) {
    const char *path = skip_ws(arg);
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) {
        ui_error("mpkg", "out of memory");
        return;
    }

    if (!*path) {
        if (!mpkg_load_index(ctx)) {
            ui_label_value("catalogue", ctx->catalog);
            mpkg_ctx_free(ctx);
            ui_error("mpkg", "no valid catalogue loaded");
            ui_line(UI_MUTED, "use 'mpkg update' or 'mpkg catalog PATH'");
            return;
        }
        mpkg_catalog_report(ctx);
        mpkg_ctx_free(ctx);
        return;
    }

    if (!mpkg_catalog_path_is_safe(path)) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "catalogue path must be absolute without ..");
        return;
    }
    char *text = malloc(MPKG_TEXT_BYTES);
    if (!text) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "out of memory");
        return;
    }
    int n = sys_fread(path, text, MPKG_TEXT_BYTES - 1);
    if (n <= 0) {
        free(text);
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "catalogue file missing or too large");
        return;
    }
    text[n] = '\0';
    json_arena_init(&ctx->arena, ctx->arena_buf, MPKG_ARENA_BYTES);
    bool ok = mpkg_index_load(&ctx->index, &ctx->arena, text, (size_t)n);
    free(text);
    if (!ok) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "catalogue rejected");
        ui_line(UI_MUTED, json_last_error());
        return;
    }
    if (!mpkg_save_catalog(path)) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "could not write /MPKG.CFG");
        return;
    }
    copy_cstr(ctx->catalog, sizeof ctx->catalog, path);
    ctx->index_loaded = true;
    mpkg_catalog_report(ctx);
    mpkg_ctx_free(ctx);
}

static void mpkg_list_row(const mpkg_package_t *pkg, const mpkg_state_t *state) {
    const mpkg_installed_t *installed = mpkg_state_find(state, pkg->name);
    const char *mark = " ";
    if (installed) {
        int ordering = 0;
        if (mpkg_version_compare(pkg->version, installed->version, &ordering) && ordering > 0)
            mark = "+"; /* upgrade available */
        else
            mark = "*"; /* installed */
    }
    char row[112];
    snprintf(row, sizeof row, " %s %-14.14s %-10.10s %-6s %s",
             mark, pkg->name, pkg->version, mpkg_kind_name(pkg->kind),
             pkg->description);
    ui_line(installed ? UI_SUCCESS : UI_TEXT, row);
}

static void mpkg_cmd_list(const char *filter) {
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) {
        ui_error("mpkg", "out of memory");
        return;
    }
    if (!mpkg_load_index(ctx) || !mpkg_load_state(ctx)) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "no catalogue; run 'mpkg update' or 'mpkg catalog PATH'");
        return;
    }

    size_t shown = 0;
    for (size_t i = 0; i < ctx->index.count; i++) {
        const mpkg_package_t *pkg = &ctx->index.packages[i];
        if (!mpkg_package_matches(pkg, filter, MPKG_KIND_UNKNOWN)) continue;
        mpkg_list_row(pkg, &ctx->state);
        shown++;
    }
    char line[64];
    snprintf(line, sizeof line, "%u of %u package(s) shown", (unsigned)shown,
             (unsigned)ctx->index.count);
    ui_line(UI_MUTED, line);
    mpkg_ctx_free(ctx);
}

static void mpkg_cmd_info(const char *name) {
    if (!*name) {
        mpkg_print_usage();
        return;
    }
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) return;
    if (!mpkg_load_index(ctx) || !mpkg_load_state(ctx)) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "no catalogue; run 'mpkg update' or 'mpkg catalog PATH'");
        return;
    }
    const mpkg_package_t *pkg = mpkg_index_find(&ctx->index, name);
    if (!pkg) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "package not found in the catalogue");
        return;
    }
    ui_title(pkg->name);
    ui_label_value("version", pkg->version);
    ui_label_value("kind", mpkg_kind_name(pkg->kind));
    char tmp[32];
    snprintf(tmp, sizeof tmp, "%lu", (unsigned long)pkg->size);
    ui_label_value("size", pkg->size ? tmp : "unknown");
    ui_label_value("destination", mpkg_kind_dir(pkg->kind));
    ui_line(UI_MUTED, pkg->description);
    ui_line(UI_MUTED, pkg->sha256);
    if (pkg->publisher[0] || pkg->source[0]) {
        if (pkg->publisher[0]) ui_label_value("publisher", pkg->publisher);
        if (pkg->source[0]) ui_label_value("source", pkg->source);
        ui_line(UI_MUTED, "provenance is self-declared; digest only matches the file");
    }
    char local[MPKG_PATH_MAX];
    if (mpkg_local_artifact_path(ctx->catalog, pkg, local, sizeof local) &&
        mpkg_path_exists(local)) {
        ui_label_value("local", local);
        if (pkg->kind == MPKG_KIND_MAPP) {
            mpkg_bite_status_t bite = mpkg_validate_bite_file(local, pkg->size);
            ui_label_value("compat", mpkg_bite_status_text(bite));
        }
    } else if (pkg->kind == MPKG_KIND_MAPP) {
        ui_line(UI_MUTED, "compatibility checked when the BITE is staged");
    }

    mpkg_action_t action = mpkg_plan(&ctx->index, &ctx->state, name, NULL);
    ui_printf(UI_TEXT, "status: %s\n", mpkg_action_name(action));
    mpkg_ctx_free(ctx);
}

static void mpkg_cmd_install(const char *args) {
    char name[MPKG_NAME_MAX];
    const char *rest = next_token(args, name, sizeof name);
    mpkg_install_opts_t opts = {
        .force = opt_flag(args, "--force"),
        .local_only = opt_flag(args, "--local"),
        .assume_trust = opt_flag(args, "--trust") || opt_flag(args, "--yes"),
    };
    (void)rest;
    if (!*name) {
        mpkg_print_usage();
        return;
    }

    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) {
        ui_error("mpkg", "out of memory");
        return;
    }
    if (!mpkg_load_index(ctx) || !mpkg_load_state(ctx)) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "no catalogue; run 'mpkg update' or 'mpkg catalog PATH'");
        return;
    }
    const mpkg_package_t *pkg = mpkg_index_find(&ctx->index, name);
    if (!pkg) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "package not found in the catalogue");
        return;
    }
    (void)mpkg_install_one(ctx, pkg, &opts);
    mpkg_ctx_free(ctx);
}

static void mpkg_cmd_upgrade(const char *args) {
    bool all = opt_flag(args, "--all");
    mpkg_install_opts_t opts = {
        .force = false,
        .local_only = opt_flag(args, "--local"),
        .assume_trust = opt_flag(args, "--trust") || opt_flag(args, "--yes"),
    };
    char name[MPKG_NAME_MAX];
    (void)next_token(args, name, sizeof name);

    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) return;
    if (!mpkg_load_index(ctx) || !mpkg_load_state(ctx)) {
        mpkg_ctx_free(ctx);
        ui_error("mpkg", "no catalogue; run 'mpkg update' or 'mpkg catalog PATH'");
        return;
    }

    int changed = 0;
    if (*name && !all) {
        const mpkg_package_t *pkg = NULL;
        mpkg_action_t action = mpkg_plan(&ctx->index, &ctx->state, name, &pkg);
        if (action != MPKG_ACTION_UPGRADE && action != MPKG_ACTION_INSTALL) {
            char line[96];
            snprintf(line, sizeof line, "%s is %s", name, mpkg_action_name(action));
            ui_line(UI_MUTED, line);
        } else if (mpkg_install_one(ctx, pkg, &opts) == MPKG_INSTALL_OK) {
            changed++;
        }
    } else {
        for (size_t i = 0; i < ctx->index.count; i++) {
            const mpkg_package_t *pkg = &ctx->index.packages[i];
            mpkg_action_t action = mpkg_plan(&ctx->index, &ctx->state, pkg->name, NULL);
            if (action != MPKG_ACTION_UPGRADE) continue;
            if (mpkg_install_one(ctx, pkg, &opts) == MPKG_INSTALL_OK) changed++;
        }
    }

    char line[64];
    snprintf(line, sizeof line, "%d package(s) updated", changed);
    ui_line(changed ? UI_SUCCESS : UI_MUTED, line);
    mpkg_ctx_free(ctx);
}

static void mpkg_cmd_installed(void) {
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) return;
    (void)mpkg_load_state(ctx);
    if (ctx->state.count == 0) {
        ui_line(UI_MUTED, "No packages installed.");
        mpkg_ctx_free(ctx);
        return;
    }
    ui_title("Installed");
    for (size_t i = 0; i < ctx->state.count; i++) {
        const mpkg_installed_t *entry = &ctx->state.entries[i];
        char row[112];
        snprintf(row, sizeof row, " %-14.14s %-10.10s %-6s %s", entry->name,
                 entry->version, mpkg_kind_name(entry->kind), entry->path);
        ui_line(UI_TEXT, row);
    }
    mpkg_ctx_free(ctx);
}

static void mpkg_cmd_verify(void) {
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) return;
    (void)mpkg_load_state(ctx);
    if (ctx->state.count == 0) {
        ui_line(UI_MUTED, "Nothing to verify.");
        mpkg_ctx_free(ctx);
        return;
    }

    int bad = 0;
    for (size_t i = 0; i < ctx->state.count; i++) {
        const mpkg_installed_t *entry = &ctx->state.entries[i];
        uint8_t digest[SHA256_DIGEST_SIZE];
        uint32_t size = 0;
        bool ok = mpkg_hash_file(entry->path, digest, &size) &&
                  sha256_hex_equal(entry->sha256, digest);
        mpkg_bite_status_t bite = MPKG_BITE_OK;
        if (ok && entry->kind == MPKG_KIND_MAPP) {
            bite = mpkg_validate_bite_file(entry->path, size);
            if (bite != MPKG_BITE_OK) ok = false;
        }
        char row[112];
        if (ok) {
            snprintf(row, sizeof row, " ok   %s", entry->name);
            ui_line(UI_SUCCESS, row);
        } else {
            snprintf(row, sizeof row, " FAIL %s (%s)", entry->name, entry->path);
            ui_line(UI_ERROR, row);
            if (bite != MPKG_BITE_OK) ui_line(UI_MUTED, mpkg_bite_status_text(bite));
            bad++;
        }
    }
    char line[64];
    snprintf(line, sizeof line, "%d of %u package(s) failed verification", bad,
             (unsigned)ctx->state.count);
    ui_line(bad ? UI_ERROR : UI_SUCCESS, line);
    mpkg_ctx_free(ctx);
}

static void mpkg_cmd_remove(const char *name) {
    if (!*name) {
        mpkg_print_usage();
        return;
    }
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) return;
    (void)mpkg_load_state(ctx);
    (void)mpkg_remove_one(ctx, name);
    mpkg_ctx_free(ctx);
}

/* Satchel Depot: browse without networking, then explicitly choose a
 * native package action. Preserve the existing mpkg command for scripts. */
static bool depot_printable(const char *s) {
    for (; *s; ++s)
        if ((unsigned char)*s < 32 || (unsigned char)*s >= 127) return false;
    return true;
}

static bool depot_eligible(const mpkg_package_t *pkg) {
    return pkg->kind == MPKG_KIND_MAPP && depot_printable(pkg->name) &&
           depot_printable(pkg->version) && depot_printable(pkg->description) &&
           depot_printable(pkg->publisher) && depot_printable(pkg->source) &&
           depot_printable(pkg->url);
}

static bool depot_file_absent(const char *path) {
    fat_file_t f;
    return fat_open(path, &f) == FAT_ERR_NOTFOUND;
}

/* Refuse ambiguous state, untracked destinations and modified installed
 * files. The underlying mpkg staged installer still validates the digest,
 * board/ABI and rollback. No auto-execution. */
static bool depot_preflight(mpkg_ctx_t *ctx, const mpkg_package_t *pkg) {
    char path[MPKG_PATH_MAX];
    mpkg_swap_paths_t swap;
    if (!mpkg_package_path(pkg, path, sizeof path) ||
        !mpkg_swap_paths_init(&swap, path)) return false;
    if (!depot_file_absent(swap.stage) || !depot_file_absent(swap.backup)) {
        ui_error("Depot", "interrupted install; resolve with mpkg first");
        return false;
    }
    const mpkg_installed_t *installed = mpkg_state_find(&ctx->state, pkg->name);
    for (size_t i = 0; i < ctx->state.count; ++i) {
        const mpkg_installed_t *item = &ctx->state.entries[i];
        if (item != installed && (ci_eq(item->path, path) || ci_eq(item->name, pkg->name))) {
            ui_error("Depot", "conflicting installed package state");
            return false;
        }
    }
    if (!installed) {
        if (ctx->state.count >= MPKG_MAX_PACKAGES || !depot_file_absent(path)) {
            ui_error("Depot", "state full or unmanaged destination; no changes");
            return false;
        }
        return true;
    }
    uint8_t digest[SHA256_DIGEST_SIZE];
    uint32_t size = 0;
    if (installed->kind != pkg->kind || strcmp(installed->path, path) ||
        !mpkg_hash_file(path, digest, &size) ||
        !sha256_hex_equal(installed->sha256, digest)) {
        ui_error("Depot", "installed destination changed; no changes");
        return false;
    }
    return true;
}

static bool depot_state_read(mpkg_ctx_t *ctx) {
    fat_file_t file;
    fat_result_t status = fat_open(MPKG_STATE_PATH, &file);
    if (status == FAT_ERR_NOTFOUND) return true;
    if (status != FAT_OK || !file.size || file.size >= MPKG_TEXT_BYTES) return false;
    char *text = malloc(MPKG_TEXT_BYTES);
    if (!text) return false;
    int32_t n = fat_read(&file, text, MPKG_TEXT_BYTES - 1);
    bool ok = false;
    if (n > 0 && (uint32_t)n == file.size) {
        const json_value_t *root = json_parse(&ctx->arena, text, (size_t)n);
        const json_value_t *list = json_get(root, "installed");
        if (json_type(root) == JSON_OBJECT && json_type(list) == JSON_ARRAY) {
            size_t count = json_count(list);
            ok = count <= MPKG_MAX_PACKAGES &&
                 mpkg_state_load(&ctx->state, &ctx->arena, text, (size_t)n) &&
                 ctx->state.count == count;
            for (size_t i = 0; ok && i < count; ++i) {
                const mpkg_installed_t *entry = &ctx->state.entries[i];
                uint8_t digest[SHA256_DIGEST_SIZE];
                ok = entry->name[0] && depot_printable(entry->name) &&
                     depot_printable(entry->version) && entry->kind != MPKG_KIND_UNKNOWN &&
                     sha256_parse_hex(entry->sha256, digest);
                for (size_t j = 0; ok && j < i; ++j)
                    if (ci_eq(entry->name, ctx->state.entries[j].name) ||
                        ci_eq(entry->path, ctx->state.entries[j].path)) ok = false;
            }
        }
    }
    free(text);
    return ok;
}

static void depot_detail(mpkg_ctx_t *ctx, const mpkg_package_t *pkg) {
    const mpkg_installed_t *installed = mpkg_state_find(&ctx->state, pkg->name);
    mpkg_action_t action = mpkg_plan(&ctx->index, &ctx->state, pkg->name, NULL);
    sys_clear();
    ui_title(pkg->name);
    ui_label_value("version", pkg->version);
    ui_label_value("status", mpkg_action_name(action));
    ui_printf(UI_TEXT, "%lu bytes\n", (unsigned long)pkg->size);
    if (pkg->description[0]) ui_line(UI_TEXT, pkg->description);
    if (pkg->publisher[0]) ui_label_value("publisher", pkg->publisher);
    if (pkg->source[0]) ui_label_value("source", pkg->source);
    ui_line(UI_MUTED, "Publisher/source self-declared. Native BITE is trusted code.");
    char local[MPKG_PATH_MAX];
    bool on_card = mpkg_local_artifact_path(ctx->catalog, pkg, local, sizeof local) &&
                   mpkg_path_exists(local);
    char destination[MPKG_PATH_MAX];
    bool installed_copy = on_card && installed &&
                          mpkg_package_path(pkg, destination, sizeof destination) &&
                          ci_eq(local, destination);
    /* An online cache beside the installed BITE is not an offline copy of
       the available upgrade. Do not advertise or validate the old file as
       the new artifact. A separate offline catalogue still works unchanged. */
    if (installed_copy && action != MPKG_ACTION_CURRENT) on_card = false;
    ui_label_value("artifact", on_card ? (installed_copy ? "installed SD copy" :
                                                        "local SD copy") : "HTTPS repository");
    if (on_card) ui_label_value("compat", mpkg_bite_status_text(mpkg_validate_bite_file(local, pkg->size)));
    if (action == MPKG_ACTION_INSTALL) ui_line(UI_ACCENT, "I Install");
    if (action == MPKG_ACTION_UPGRADE) ui_line(UI_ACCENT, "U Update");
    if (installed) ui_line(UI_ACCENT, "R Remove");
    ui_line(UI_MUTED, "Esc Back");
    int ch = sys_getchar();
    bool install = (ch == 'i' || ch == 'I') && action == MPKG_ACTION_INSTALL;
    bool upgrade = (ch == 'u' || ch == 'U') && action == MPKG_ACTION_UPGRADE;
    bool remove = (ch == 'r' || ch == 'R') && installed;
    if (!install && !upgrade && !remove) return;
    if (depot_preflight(ctx, pkg)) {
        if (remove) {
            char answer[8];
            int n = app_read_line("Remove this installed BITE? [y/N] ", answer, sizeof answer);
            if (n == 1 && (answer[0] == 'y' || answer[0] == 'Y'))
                (void)mpkg_remove_one(ctx, pkg->name);
            else ui_line(UI_MUTED, "Cancelled; no changes");
        } else {
            mpkg_install_opts_t opts = {.force=false, .local_only=!net_is_connected(),
                                        .assume_trust=false};
            (void)mpkg_install_one(ctx, pkg, &opts);
        }
    }
    ui_line(UI_MUTED, "Press a key to return");
    (void)sys_getchar();
}

void app_depot(const char *arg) {
    const char *filter = skip_ws(arg);
    if (ci_eq(filter, "refresh")) {mpkg_cmd_update();return;}
    if (ci_eq(filter, "installed")) {mpkg_cmd_installed();return;}
    if (ci_eq(filter, "verify")) {mpkg_cmd_verify();return;}
    if (ci_eq(filter, "help")) {
        ui_title("Satchel Depot");
        ui_line(UI_TEXT, "depot [search]   browse a selected BITE catalogue");
        ui_line(UI_TEXT, "depot refresh    explicitly refresh via HTTPS");
        ui_line(UI_TEXT, "depot installed  list installed packages");
        ui_line(UI_TEXT, "depot verify     recheck installed packages");
        ui_line(UI_MUTED, "Use mpkg repo URL or mpkg catalog PATH to select a source.");
        return;
    }
    mpkg_ctx_t *ctx = mpkg_ctx_new();
    if (!ctx) {ui_error("Depot", "out of memory");return;}
    fat_file_t catalogue;
    mpkg_catalog_path(ctx->catalog, sizeof ctx->catalog);
    if (fat_open(ctx->catalog, &catalogue) != FAT_OK ||
        !catalogue.size || catalogue.size >= MPKG_TEXT_BYTES ||
        !mpkg_load_index(ctx) || ctx->index.rejected || !depot_state_read(ctx)) {
        mpkg_ctx_free(ctx);
        ui_error("Depot", "no valid catalogue or install state");
        ui_line(UI_MUTED, "Use mpkg catalog PATH or depot refresh");
        return;
    }
    char query[32];
    snprintf(query, sizeof query, "%s", filter);
    int selected = 0;
    for (;;) {
        ui_launcher_row_t rows[MPKG_MAX_PACKAGES];
        size_t indices[MPKG_MAX_PACKAGES];
        int count = 0;
        for (size_t i = 0; i < ctx->index.count; ++i) {
            const mpkg_package_t *pkg = &ctx->index.packages[i];
            if (!depot_eligible(pkg) || !mpkg_package_matches(pkg, query, MPKG_KIND_MAPP)) continue;
            mpkg_action_t action = mpkg_plan(&ctx->index, &ctx->state, pkg->name, NULL);
            const char *tag = action == MPKG_ACTION_INSTALL ? "NEW" :
                              action == MPKG_ACTION_UPGRADE ? "UPDATE" : "INST";
            indices[count] = i;
            rows[count++] = (ui_launcher_row_t){pkg->name, "+", tag};
        }
        if (!count) rows[0] = (ui_launcher_row_t){"No matching BITE apps", "", ""};
        bool changed = false;
        ui_launcher_t view = {.row=rows,.count=count?count:1,.query=query,.selected=selected,
            .query_changed=&changed,.query_out=query,.query_capacity=sizeof query,.commands=true,
            .title="Satchel Depot",.footer="Filter  Enter details  Esc back"};
        int pick = ui_launcher(&view);
        selected = view.selected;
        if (changed) {selected=0;continue;}
        if (pick < 0) break;
        if (pick >= count) continue;
        depot_detail(ctx, &ctx->index.packages[indices[pick]]);
        /* Reload recorded state after modifying actions rather than using a
           stale list. Fail closed if state is no longer readable. */
        memset(&ctx->state, 0, sizeof ctx->state);
        if (!depot_state_read(ctx)) {
            ui_error("Depot", "install state unreadable; exiting");
            break;
        }
    }
    mpkg_ctx_free(ctx);
    sys_clear();
}

void app_mpkg(const char *arg) {
    char cmd[APP_TOKEN_MAX];
    const char *rest = next_token(arg, cmd, sizeof cmd);

    if (!*cmd || ci_eq(cmd, "help") || ci_eq(cmd, "?")) {
        mpkg_print_usage();
        return;
    }
    if (ci_eq(cmd, "repo")) { mpkg_cmd_repo(rest); return; }
    if (ci_eq(cmd, "update")) { mpkg_cmd_update(); return; }
    if (ci_eq(cmd, "catalog") || ci_eq(cmd, "offline")) {
        mpkg_cmd_catalog(rest);
        return;
    }
    if (ci_eq(cmd, "list") || ci_eq(cmd, "search")) { mpkg_cmd_list(skip_ws(rest)); return; }
    if (ci_eq(cmd, "installed")) { mpkg_cmd_installed(); return; }
    if (ci_eq(cmd, "info")) { mpkg_cmd_info(skip_ws(rest)); return; }
    if (ci_eq(cmd, "install") || ci_eq(cmd, "add")) { mpkg_cmd_install(rest); return; }
    if (ci_eq(cmd, "upgrade") || ci_eq(cmd, "update-all")) { mpkg_cmd_upgrade(rest); return; }
    if (ci_eq(cmd, "remove") || ci_eq(cmd, "uninstall")) { mpkg_cmd_remove(skip_ws(rest)); return; }
    if (ci_eq(cmd, "verify")) { mpkg_cmd_verify(); return; }

    mpkg_print_usage();
}

#else /* !PICO_CYW43_SUPPORTED */

/*
 * Non-Wi-Fi builds link only this stub: no JSON, SHA-256, TLS, or download
 * code is pulled in, so the RP2040 and plain Pico 2 images stay unchanged.
 */
void app_mpkg(const char *arg) {
    (void)arg;
    ui_error("mpkg", "needs the Pico 2 W firmware (Wi-Fi + TLS)");
    ui_line(UI_MUTED, "  Build/flash PicoOS_*_pico2w.uf2 to install packages.");
}

void app_depot(const char *arg) {
    (void)arg;
    ui_error("Depot", "requires Pico 2 W firmware");
}

#endif /* PICO_CYW43_SUPPORTED */
