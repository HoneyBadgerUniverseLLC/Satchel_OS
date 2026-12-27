/* Exercise the actual firmware parser against the host wire format. */
#include "core/hblink_catalog.h"
#include <assert.h>
#include <stdio.h>
int main(void) {
    char buffer[8192];
    size_t len = fread(buffer, 1, sizeof buffer, stdin);
    hb_catalog_t catalog;
    if (!hb_catalog_parse(buffer, len, &catalog)) return 1;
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
