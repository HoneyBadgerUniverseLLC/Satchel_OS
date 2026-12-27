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
}
