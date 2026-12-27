#include "core/navigator.h"
#include "test_util.h"

void test_navigator(void) {
    navigator_gopher_t u;
    CHECK(navigator_gopher_parse("gopher://example.org", &u));
    CHECK_STR_EQ(u.host, "example.org");
    CHECK_EQ(u.port, 70);
    CHECK_EQ(u.type, '1');
    CHECK_STR_EQ(u.selector, "");
    CHECK(navigator_gopher_parse("gopher://127.0.0.1:7070/0/docs/hello%20world", &u));
    CHECK_EQ(u.port, 7070);
    CHECK_EQ(u.type, '0');
    CHECK_STR_EQ(u.selector, "/docs/hello world");
    const char *bad[] = {"gopher://",
                         "gopher://user@host/1",
                         "gopher://host:0/1",
                         "gopher://host:65536/1",
                         "gopher://host:123456/1",
                         "gopher://host:abc/1",
                         "gopher://host/7search",
                         "gopher://host/9file",
                         "gopher://host/0%0d%0aextra",
                         "gopher://host/1%09q",
                         "gopher://host/0%00",
                         "gopher://host/0%",
                         "gopher://host/0%0",
                         "gopher://host/0%zz",
                         "gopher://host/0raw space",
                         "gopher://host/0a?query",
                         "gopher://host/0a#fragment",
                         "http://host/1",
                         "gopher://host/0\ncommand"};
    for (size_t i = 0; i < sizeof bad / sizeof bad[0]; ++i)
        CHECK(!navigator_gopher_parse(bad[i], &u));
    char long_url[400];
    memset(long_url, 'a', sizeof long_url);
    memcpy(long_url, "gopher://h/0", 12);
    long_url[sizeof long_url - 1] = 0;
    CHECK(!navigator_gopher_parse(long_url, &u));
    CHECK_EQ(navigator_gopher_end(".\r\n", 3), 0);
    CHECK_EQ(navigator_gopher_end("hello\r\n.\r\n", 10), 7);
    CHECK_EQ(navigator_gopher_end("..\r\n.\r\n", 7), 4);
    CHECK_EQ(navigator_gopher_end("abc.\r\n", 6), -1);
    CHECK_EQ(navigator_gopher_end("hello\r\n.\r", 9), -1);
    CHECK_EQ(navigator_gopher_end("a\0.\r\n", 5), -1);

    navigator_gemini_t g;
    CHECK(navigator_gemini_parse("gemini://example.org", &g));
    CHECK_STR_EQ(g.host, "example.org");
    CHECK_STR_EQ(g.uri, "gemini://example.org/");
    CHECK_EQ(g.port, 1965);
    CHECK(navigator_gemini_parse("gemini://host:1966/a%20b?c%20d", &g));
    CHECK_EQ(g.port, 1966);
    CHECK_STR_EQ(g.uri, "gemini://host:1966/a%20b?c%20d");
    CHECK(navigator_gemini_parse("gemini://host?query", &g));
    CHECK_STR_EQ(g.uri, "gemini://host/?query");
    const char *bad_g[] = {"gemini://",
                           "gemini://user@host/",
                           "gemini://host:0/",
                           "gemini://host:65536/",
                           "gemini://host:123456/",
                           "gemini://host:x/",
                           "gemini://host:1965x/",
                           "gemini://host/#frag",
                           "gemini://host/a b",
                           "gemini://host/a\r\n",
                           "gemini://host/%0d%0a",
                           "gemini://host/%00",
                           "gemini://host/%7F",
                           "gemini://host/%",
                           "gemini://host/%x0",
                           "gemini://host/a\\b",
                           "gemini://host/a\"b",
                           "gopher://host/"};
    for (size_t i = 0; i < sizeof bad_g / sizeof bad_g[0]; ++i)
        CHECK(!navigator_gemini_parse(bad_g[i], &g));
    memset(long_url, 'x', sizeof long_url);
    memcpy(long_url, "gemini://h/", 11);
    long_url[sizeof long_url - 1] = 0;
    CHECK(!navigator_gemini_parse(long_url, &g));
    navigator_gemini_reply_t reply;
    const char *ok = "20 text/gemini; charset=utf-8\r\n# Hello\n";
    CHECK(navigator_gemini_reply(ok, strlen(ok), &reply));
    CHECK_EQ(reply.status, 20);
    CHECK(navigator_gemini_text_type(ok + reply.meta_at, reply.meta_len));
    CHECK_STR_EQ(ok + reply.body_at, "# Hello\n");
    const char *redirect = "30 gemini://host/new\r\n";
    CHECK(navigator_gemini_reply(redirect, strlen(redirect), &reply));
    CHECK_EQ(reply.status, 30);
    CHECK_EQ(reply.body_at, strlen(redirect));
    CHECK(navigator_gemini_reply("51\r\n", 4, &reply));
    CHECK_EQ(reply.status, 51);
    CHECK(navigator_gemini_reply("10 Search\r\n", 11, &reply));
    const char *bad_reply[] = {"00 a\r\n",        "70 a\r\n",        "2x a\r\n",
                               "20\r\n",          "20 \r\n",         "20 text/plain\n",
                               "20 text/plain\r", "30 /new\r\nbody", "20 te\x1bxt/plain\r\n"};
    for (size_t i = 0; i < sizeof bad_reply / sizeof bad_reply[0]; ++i)
        CHECK(!navigator_gemini_reply(bad_reply[i], strlen(bad_reply[i]), &reply));
    CHECK(!navigator_gemini_reply("20 text\0/plain\r\n", 16, &reply));
    char header[1030];
    memcpy(header, "20 ", 3);
    memset(header + 3, 'a', 1025);
    memcpy(header + 1028, "\r\n", 2);
    CHECK(!navigator_gemini_reply(header, sizeof header, &reply));
    memcpy(header + 1027, "\r\n", 2);
    CHECK(navigator_gemini_reply(header, sizeof header - 1, &reply));
    CHECK_EQ(reply.meta_len, 1024);
    CHECK(navigator_gemini_text_type("TEXT/PLAIN", 10));
    CHECK(navigator_gemini_text_type("text/gemini;lang=en", 19));
    CHECK(!navigator_gemini_text_type("text/geminix", 12));
    CHECK(!navigator_gemini_text_type("application/octet-stream", 24));
    CHECK(!navigator_gemini_text_type("text/html", 9));

    navigator_links_t links = {0};
    char target[NAVIGATOR_GEMINI_URI_MAX];
    const char *base = "gemini://host:1966/a/b/page?old";
    const struct {
        const char *ref, *expected;
    } refs[] = {
        {"next", "gemini://host:1966/a/b/next"},
        {"../next", "gemini://host:1966/a/next"},
        {"./next", "gemini://host:1966/a/b/next"},
        {"/root", "gemini://host:1966/root"},
        {"?new%20q", "gemini://host:1966/a/b/page?new%20q"},
        {"../../../root", "gemini://host:1966/root"},
        {"../", "gemini://host:1966/a/"},
        {"..", "gemini://host:1966/a/"},
        {".", "gemini://host:1966/a/b/"},
        {"/a/../b/./c?x=/../", "gemini://host:1966/b/c?x=/../"},
        {"gemini://other/", "gemini://other/"},
        {"https://example.org/docs", "https://example.org/docs"},
        {"gopher://other/1", "gopher://other/1"},
    };
    for (size_t i = 0; i < sizeof refs / sizeof refs[0]; ++i) {
        CHECK(navigator_link_resolve(base, refs[i].ref, strlen(refs[i].ref), target));
        CHECK_STR_EQ(target, refs[i].expected);
    }
    const char *bad_refs[] = {"//other/",
                              "http://host/",
                              "javascript:run",
                              "#frag",
                              "a#frag",
                              "gemini://u@host/",
                              "gemini://host:0/",
                              "https://host:80/",
                              "https://host/path?q",
                              "gopher://host/7search",
                              "%00",
                              "%0d%0a",
                              "bad url",
                              "x\\y",
                              "gemini://host/\n"};
    for (size_t i = 0; i < sizeof bad_refs / sizeof bad_refs[0]; ++i)
        CHECK(!navigator_link_resolve(base, bad_refs[i], strlen(bad_refs[i]), target));
    CHECK(!navigator_link_resolve(base, "a\0b", 3, target));
    CHECK(!navigator_link_resolve(base, long_url, sizeof long_url - 1, target));
    CHECK(!navigator_link_resolve(NULL, "relative", 8, target));
    CHECK(navigator_link_https("https://host:443/a%20b"));
    CHECK(!navigator_link_https("https://host:443evil/"));
    CHECK(!navigator_link_https("https://host/%0a"));
    CHECK(!navigator_link_https("https://host/%"));
    CHECK(!navigator_link_https("https://host@evil/"));
    const char line[] = "=> ../next A link";
    CHECK_EQ(navigator_link_gemtext(&links, base, line, strlen(line)), 1);
    CHECK_STR_EQ(links.entries[0].target, "gemini://host:1966/a/next");
    CHECK_STR_EQ(links.entries[0].label, "A link");
    const char unsafe[] = "=> /x spam\x1b[31m";
    CHECK_EQ(navigator_link_gemtext(&links, base, unsafe, strlen(unsafe)), 2);
    CHECK_STR_EQ(links.entries[1].label, "spam?[31m");
    CHECK_EQ(navigator_link_gemtext(&links, base, "prefix => /x", 12), 0);
    const char menu[] = "0A file\t/dir/a b%?#\thost\t7070";
    CHECK_EQ(navigator_link_gopher(&links, menu, strlen(menu)), 3);
    CHECK_STR_EQ(links.entries[2].target, "gopher://host:7070/0/dir/a%20b%25%3F%23");
    CHECK(navigator_gopher_parse(links.entries[2].target, &u));
    CHECK_STR_EQ(u.selector, "/dir/a b%?#");
    const char *bad_menu[] = {"iInfo\t/\thost\t70",      "9Binary\t/\thost\t70",
                              "0abc\t/\tuser@host\t70",  "1abc\t/\thost\t0",
                              "1abc\t/\thost\t65536",    "1abc\t/\thost\t70\textra",
                              "0abc\t/\nhost\thost\t70", "0abc\t/\t\t70",
                              "0abc\t/\thost\t7x",       "0bad"};
    for (size_t i = 0; i < sizeof bad_menu / sizeof bad_menu[0]; ++i)
        CHECK_EQ(navigator_link_gopher(&links, bad_menu[i], strlen(bad_menu[i])), 0);
    const char plain[] = "  https://site/path  ";
    CHECK_EQ(navigator_link_plain(&links, plain, strlen(plain)), 4);
    CHECK_STR_EQ(links.entries[3].target, "https://site/path");
    CHECK_EQ(navigator_link_plain(&links, "go https://site/", 16), 0);
    CHECK_EQ(navigator_link_plain(&links, "https://site/\0x", 15), 0);
    for (unsigned i = links.count; i < NAVIGATOR_LINK_MAX; ++i)
        CHECK_EQ(navigator_link_add(&links, "gemini://host/", NULL, 0), (int)i + 1);
    CHECK_EQ(navigator_link_add(&links, "gemini://host/", NULL, 0), 0);
    CHECK_EQ(links.count, NAVIGATOR_LINK_MAX);
    CHECK_EQ(navigator_link_number("1"), 1);
    CHECK_EQ(navigator_link_number("12"), 12);
    CHECK_EQ(navigator_link_number("13"), 0);
    CHECK_EQ(navigator_link_number("0"), 0);
    CHECK_EQ(navigator_link_number("2x"), 0);
    CHECK_EQ(navigator_link_number("99999999999999"), 0);
}
