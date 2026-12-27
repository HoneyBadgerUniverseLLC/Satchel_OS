/* SPDX-License-Identifier: GPL-3.0-only
 * Optional host-only deterministic malformed-input regression for 7.0.
 * Compile with ASan and UBSan; see docs/qualification/7.0-BETA.md.
 */
#include "core/navigator.h"
#include "core/hblink_catalog.h"
#include "core/remote_console.h"
#include <assert.h>
#include <stdlib.h>
#include <stdio.h>
static uint32_t rng = 0x5a72d19bu;
static uint32_t next(void) {
    rng ^= rng << 13;
    rng ^= rng >> 17;
    rng ^= rng << 5;
    return rng;
}
static const char *seeds[] = {"gopher://example.org/1/",
                              "gemini://example.org/a/b?c",
                              "https://host:443",
                              "=> ../x Label",
                              "1Label\t/dir\thost\t70",
                              "20 text/gemini\r\nbody",
                              "HBRC/1 1 INFO\n",
                              "HBLINK 2\n",
                              "HTTP/1.1 200 OK\r\nContent-Length: 3\r\n\r\nabc",
                              "text/gemini; charset=utf-8",
                              "../x",
                              "gopher://host/0%20text"};
int main(void) {
    for (unsigned n = 0; n < 20000; n++) {
        const char *seed = seeds[n % (sizeof seeds / sizeof *seeds)];
        size_t orig = strlen(seed), len = next() % 2 ? orig : next() % 8193;
        char *b = malloc(len + 1);
        assert(b);
        for (size_t j = 0; j < len; j++)
            b[j] = (j < orig) ? seed[j] : (char)(next() & 255);
        unsigned mutations = next() % 9;
        for (unsigned k = 0; k < mutations && len; k++) {
            size_t at = next() % len;
            b[at] = (char)(next() & 255);
        }
        b[len] = 0;
        navigator_gopher_t g;
        navigator_gemini_t gem;
        navigator_gemini_reply_t rep;
        navigator_links_t links = {0};
        char resolved[NAVIGATOR_GEMINI_URI_MAX];
        hb_catalog_t cat;
        rcon_operation_t op;
        rcon_endpoint_t end;
        size_t off, body;
        (void)navigator_gopher_parse(b, &g);
        (void)navigator_gemini_parse(b, &gem);
        (void)navigator_gopher_end(b, len);
        (void)navigator_gemini_reply(b, len, &rep);
        (void)navigator_gemini_text_type(b, len);
        (void)navigator_link_plain(&links, b, len);
        (void)navigator_link_gemtext(&links, "gemini://example.org/a/b", b, len);
        (void)navigator_link_gopher(&links, b, len);
        (void)navigator_link_resolve("gemini://example.org/a/b", b, len, resolved);
        assert(links.count <= NAVIGATOR_LINK_MAX);
        for (unsigned i = 0; i < links.count; i++)
            assert(navigator_link_valid(links.entries[i].target));
        (void)hb_catalog_parse_version(b, len, &cat, 1);
        (void)hb_catalog_parse_version(b, len, &cat, 2);
        if (hb_sync_http_body(b, len, &off, &body)) assert(off <= len && body == len - off);
        (void)rcon_parse(b, len, (next() % 64) + 1, &op);
        (void)rcon_endpoint(b, &end);
        (void)rcon_token_valid(b);
        (void)rcon_response_length(b);
        free(b);
    }
    puts("PARSER STRESS PASS: 20000 deterministic mutated inputs, ASan/UBSan");
    return 0;
}
