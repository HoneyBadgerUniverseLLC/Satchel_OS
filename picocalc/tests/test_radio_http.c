// SPDX-License-Identifier: GPL-3.0-only
#include "test_util.h"
#include "core/radio_http.h"

static int header(radio_http_t *s, const char *h) {
    memset(s, 0, sizeof *s);
    int status = 0;
    while (*h && status == 0)
        status = radio_header_byte(s, (uint8_t)*h++);
    return status;
}
void test_radio_http(void) {
    radio_http_t s;
    radio_url_t u;
    CHECK(radio_url_parse("http://LOCALhost:8765/live.mp3", &u));
    CHECK_STR_EQ(u.host, "localhost");
    CHECK_STR_EQ(u.path, "/live.mp3");
    CHECK_EQ(u.port, 8765);
    CHECK(radio_url_parse("http://example.org", &u));
    CHECK_EQ(u.port, 80);
    CHECK_STR_EQ(u.path, "/");
    CHECK(!radio_url_parse(NULL, &u));
    CHECK(!radio_url_parse("https://example.org/stream", &u));
    CHECK(!radio_url_parse("http://user@host/x", &u));
    CHECK(!radio_url_parse("http://host:0/x", &u));
    CHECK(!radio_url_parse("http://host:65536/x", &u));
    CHECK(!radio_url_parse("http://host:4x/x", &u));
    CHECK(!radio_url_parse("http://host/x\r\nInjected:1", &u));
    CHECK(!radio_url_parse("http://host/x#frag", &u));
    CHECK(!radio_url_parse("http:///x", &u));
    char large[400];
    memset(large, 'a', sizeof large);
    large[sizeof large - 1] = 0;
    memcpy(large, "http://", 7);
    CHECK(!radio_url_parse(large, &u));
    memcpy(large, "http://host/", 12);
    CHECK(!radio_url_parse(large, &u));

    CHECK_EQ(header(&s, "HTTP/1.0 200 OK\r\nContent-Type: audio/mpeg\r\nContent-Length: 2\r\n\r\n"),
             1);
    CHECK(s.ready && s.length_known);
    CHECK_EQ(s.body_left, 2);
    CHECK_EQ(radio_body_byte(&s, 0xff), 1);
    CHECK_EQ(radio_body_byte(&s, 0xe3), 1);
    CHECK_EQ(radio_body_byte(&s, 0x00), -1);
    CHECK_EQ(header(&s, "ICY 200 OK\r\nIcy-MetaInt: 3\r\nContent-Type: audio/mpeg\r\n\r\n"), 1);
    CHECK_EQ(s.interval, 3);
    for (int i = 0; i < 3; i++)
        CHECK_EQ(radio_body_byte(&s, (uint8_t)i), 1);
    CHECK_EQ(radio_body_byte(&s, 2), 0);
    char meta[32] = "StreamTitle='Fixture title';";
    for (size_t i = 0; i < sizeof meta; i++)
        CHECK_EQ(radio_body_byte(&s, (uint8_t)meta[i]), 0);
    CHECK(s.title_changed);
    CHECK_STR_EQ(s.title, "Fixture title");
    for (int i = 0; i < 3; i++)
        CHECK_EQ(radio_body_byte(&s, (uint8_t)i), 1);
    CHECK_EQ(radio_body_byte(&s, 0), 0);
    CHECK_EQ(radio_body_byte(&s, 44), 1);
    CHECK_EQ(radio_body_byte(&s, 45), 1);
    CHECK_EQ(radio_body_byte(&s, 46), 1);
    CHECK_EQ(radio_body_byte(&s, 255), 0);
    bool skipped = true;
    for (int i = 0; i < 4080; i++)
        if (radio_body_byte(&s, 'a') != 0) skipped = false;
    CHECK(skipped);
    CHECK_EQ(s.meta_left, 0);
    CHECK_EQ(radio_body_byte(&s, 1), 1);

    CHECK_EQ(header(&s, "HTTP/1.1 404 Not Found\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 2000 Fake\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.0 302 Found\r\nLocation: /new\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nContent-Encoding: gzip\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nContent-Type: audio/aac\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "ICY 200 OK\r\nicy-metaint: 0\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "ICY 200 OK\r\nicy-metaint: 999999999999999999999\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "ICY 200 OK\r\nicy-metaint: 1\r\nicy-metaint: 2\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nContent-Length: 1\r\nContent-Length: 2\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nContent-Length: 18446744073709551616\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nBadHeader\r\n\r\n"), -1);
    CHECK_EQ(header(&s, "HTTP/1.1 200 OK\r\nContent-Type: AuDio/mPeG\r\n\r\n"), 1);
    memset(&s, 0, sizeof s);
    int status = 0;
    for (size_t i = 0; i < sizeof s.header && status == 0; i++)
        status = radio_header_byte(&s, 'a');
    CHECK_EQ(status, -1);
    memset(&s, 0, sizeof s);
    CHECK_EQ(radio_header_byte(&s, 0), -1);
}
