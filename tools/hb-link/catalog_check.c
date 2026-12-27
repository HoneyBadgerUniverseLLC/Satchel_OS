/* Exercise the actual firmware parser against the host wire format. */
#include "core/hblink_catalog.h"
#include <assert.h>
#include <stdio.h>
int main(int argc, char **argv) {
    char buffer[HB_CATALOG_FILE_MAX + 1024];
    size_t len = fread(buffer, 1, sizeof buffer - 1, stdin);
    buffer[len] = '\0';
    if (argc == 2 && strcmp(argv[1], "http") == 0) {
        size_t offset, length;
        if (!hb_sync_http_body(buffer, len, &offset, &length)) return 1;
        return fwrite(buffer + offset, 1, length, stdout) == length ? 0 : 2;
    }
    hb_catalog_t catalog;
    if (argc == 2 && strcmp(argv[1], "plan") == 0) {
        const char *split = strstr(buffer, "\nNEXT\n");
        if (!split || !hb_catalog_parse_version(buffer, (size_t)(split - buffer) + 1, &catalog, 2))
            return 1;
        hb_catalog_t remote;
        split += 6;
        if (!hb_catalog_parse_version(split, len - (size_t)(split - buffer), &remote, 2)) return 1;
        hb_sync_plan_t plan = hb_catalog_plan(&catalog, &remote);
        printf("%u %u %u %u\n", plan.pull, plan.push, plan.conflicts, plan.same);
        return 0;
    }
    unsigned version = argc == 2 && strcmp(argv[1], "v2") == 0 ? 2 : 1;
    if (!hb_catalog_parse_version(buffer, len, &catalog, version)) return 1;
    for (unsigned i = 0; i < catalog.count; ++i) {
        hb_catalog_entry_t copy = catalog.entries[i];
        assert(hb_catalog_find(&catalog, copy.name) == (int)i);
        assert(hb_catalog_same(&copy, &catalog.entries[i]));
        copy.digest[0] ^= 1;
        assert(!hb_catalog_same(&copy, &catalog.entries[i]));
        copy = catalog.entries[i];
        ++copy.size;
        assert(!hb_catalog_same(&copy, &catalog.entries[i]));
        char hex[SHA256_HEX_SIZE];
        sha256_hex(catalog.entries[i].digest, hex);
        printf("%s %lu %s\n", copy.name, (unsigned long)catalog.entries[i].size, hex);
    }
    assert(hb_catalog_find(&catalog, "NOSUCH") < 0);
    return 0;
}
