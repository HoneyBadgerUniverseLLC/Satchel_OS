// SPDX-License-Identifier: GPL-3.0-only
#include "test_util.h"
#include <stdio.h>
#include <string.h>
#include "../src/core/radio_library.h"

static void set_station(radio_station_t *s, const char *name, const char *url, bool favorite) {
    memset(s, 0, sizeof *s);
    snprintf(s->name, sizeof s->name, "%.*s", (int)sizeof s->name - 1, name);
    snprintf(s->url, sizeof s->url, "%.*s", (int)sizeof s->url - 1, url);
    s->favorite = favorite;
}

void test_radio_library_policy(void) {
    radio_library_t l, r;
    char data[RADIO_FILE_MAX];
    char buf[RADIO_FILE_MAX + 1];

    memset(&l, 0xff, sizeof l);
    radio_factory(&l);
    CHECK_EQ(l.count, 0);
    CHECK_EQ(l.selected, 0);
    CHECK_EQ(l.volume, 70);
    for (unsigned i = 0; i < RADIO_CAP; ++i) {
        CHECK(!l.station[i].name[0]);
        CHECK(!l.station[i].url[0]);
        CHECK(!l.station[i].favorite);
    }

    int n = radio_encode(&l, data, sizeof data);
    CHECK(n > 0);
    CHECK(radio_decode(&r, data, (size_t)n));
    CHECK_EQ(r.count, 0);
    CHECK_EQ(r.volume, 70);

    l.count = 1;
    set_station(&l.station[0], "Local test", "http://example.invalid/tone", true);
    CHECK(radio_station_valid(&l.station[0]));
    n = radio_encode(&l, data, sizeof data);
    CHECK(n > 0);
    CHECK(radio_decode(&r, data, (size_t)n));
    CHECK_EQ(r.count, 1);
    CHECK_EQ(r.selected, 0);
    CHECK_STR_EQ(r.station[0].name, "Local test");
    CHECK_STR_EQ(r.station[0].url, "http://example.invalid/tone");
    CHECK(r.station[0].favorite);

    l.volume = 101;
    CHECK(radio_encode(&l, data, sizeof data) < 0);
    l.volume = 70;
    l.selected = 2;
    CHECK(radio_encode(&l, data, sizeof data) < 0);
    l.selected = 0;
    l.count = RADIO_CAP + 1;
    CHECK(radio_encode(&l, data, sizeof data) < 0);
    l.count = 1;
    CHECK(radio_encode(&l, data, 4) < 0);
    l.station[0].name[0] = '\x01';
    CHECK(!radio_station_valid(&l.station[0]));
    CHECK(radio_encode(&l, data, sizeof data) < 0);
    set_station(&l.station[0], "Local test", "https://example.invalid/tone", false);
    CHECK(!radio_station_valid(&l.station[0]));
    set_station(&l.station[0], "Local test", "http://example.invalid/tone", false);
    memset(l.station[0].name, 'A', sizeof l.station[0].name);
    CHECK(!radio_station_valid(&l.station[0]));
    memset(l.station[0].name, 'A', sizeof l.station[0].name - 1);
    l.station[0].name[sizeof l.station[0].name - 1] = 0;
    CHECK(radio_station_valid(&l.station[0]));

    char crlf[] = "RADIO1\t55\t1\r\n1\tLocal test\thttp://example.invalid:8000/live.mp3\r\n";
    CHECK(radio_decode(&r, crlf, sizeof crlf - 1));
    CHECK_EQ(r.volume, 55);
    CHECK_EQ(r.selected, 1);
    CHECK_EQ(r.count, 1);
    CHECK(r.station[0].favorite);
    CHECK_STR_EQ(r.station[0].name, "Local test");
    CHECK_STR_EQ(r.station[0].url, "http://example.invalid:8000/live.mp3");

    char bad[] = "RADIO1\t70\t0\n0\tLocal\thttp://example.invalid/\n";
    CHECK(!radio_decode(&r, bad, sizeof bad - 2)); /* missing final newline */
    CHECK(!radio_decode(&r, bad, 0));
    memcpy(buf, bad, sizeof bad);
    buf[3] = '\0';
    CHECK(!radio_decode(&r, buf, sizeof bad - 1));
    const char nul[] = "RADIO1\t70\t0\n0\tLocal\thttp://example.invalid/\n";
    memcpy(buf, nul, sizeof nul);
    buf[8] = '\0';
    CHECK(!radio_decode(&r, buf, sizeof nul - 1));
    const char *bad_headers[] = {
        "RADIO2\t70\t0\n", "RADIO1\t101\t0\n", "RADIO1\t70\t1\n", "RADIO1\t70\tx\n", "RADIO1\t70\n",
    };
    for (size_t i = 0; i < sizeof bad_headers / sizeof bad_headers[0]; ++i) {
        memcpy(buf, bad_headers[i], strlen(bad_headers[i]) + 1);
        CHECK(!radio_decode(&r, buf, strlen(bad_headers[i])));
    }
    const char *bad_lines[] = {
        "RADIO1\t70\t0\n2\tLocal\thttp://example.invalid/\n",
        "RADIO1\t70\t0\n0\tLocal\n",
        "RADIO1\t70\t0\n0\tLocal\thttps://example.invalid/\n",
        "RADIO1\t70\t0\n0\tBad\tName\thttp://example.invalid/\n",
        "RADIO1\t70\t0\n0\tBad\x1fName\thttp://example.invalid/\n",
        "RADIO1\t70\t0\n",
    };
    for (size_t i = 0; i < sizeof bad_lines / sizeof bad_lines[0]; ++i) {
        memcpy(buf, bad_lines[i], strlen(bad_lines[i]) + 1);
        bool ok = radio_decode(&r, buf, strlen(bad_lines[i]));
        if (i == sizeof bad_lines / sizeof bad_lines[0] - 1) CHECK(ok);
        else
            CHECK(!ok);
    }
    char long_name[300];
    snprintf(long_name, sizeof long_name, "RADIO1\t70\t0\n0\t%.25s\thttp://example.invalid/\n",
             "abcdefghijklmnopqrstuvwxyz");
    CHECK(!radio_decode(&r, long_name, strlen(long_name)));
    char long_url[300];
    char url[200];
    memset(url, 'a', sizeof url - 1);
    url[0] = '/';
    url[sizeof url - 1] = 0;
    snprintf(long_url, sizeof long_url, "RADIO1\t70\t0\n0\tLocal\thttp://h%s\n", url);
    CHECK(!radio_decode(&r, long_url, strlen(long_url)));
    char many[1024];
    size_t off = (size_t)snprintf(many, sizeof many, "RADIO1\t70\t0\n");
    for (unsigned i = 0; i < RADIO_CAP + 1; ++i)
        off += (size_t)snprintf(many + off, sizeof many - off, "0\tS%u\thttp://h/%u\n", i, i);
    CHECK(!radio_decode(&r, many, off));
    memset(buf, 'x', RADIO_FILE_MAX);
    CHECK(!radio_decode(&r, buf, RADIO_FILE_MAX));

    memset(&l, 0, sizeof l);
    radio_factory(&l);
    l.volume = 35;
    l.count = RADIO_CAP;
    l.selected = RADIO_CAP;
    for (unsigned i = 0; i < RADIO_CAP; ++i) {
        char name[32], station_url[64];
        snprintf(name, sizeof name, "Station %02u", i);
        snprintf(station_url, sizeof station_url, "http://127.0.0.1:8000/s%u", i);
        set_station(&l.station[i], name, station_url, (i & 1u) != 0);
        CHECK(radio_station_valid(&l.station[i]));
    }
    n = radio_encode(&l, data, RADIO_FILE_MAX);
    CHECK(n > 0 && n < RADIO_FILE_MAX);
    CHECK(radio_decode(&r, data, (size_t)n));
    CHECK_EQ(r.count, RADIO_CAP);
    CHECK_EQ(r.selected, RADIO_CAP);
    CHECK_EQ(r.volume, 35);
    CHECK(r.station[RADIO_CAP - 1].favorite);
    CHECK_STR_EQ(r.station[RADIO_CAP - 1].name, "Station 19");

    radio_station_t s;
    const char *valid_urls[] = {"http://Example.COM:8080/path?q=1", "http://127.0.0.1/", "http://h",
                                "http://a-b.c:65535/x"};
    for (size_t i = 0; i < sizeof valid_urls / sizeof valid_urls[0]; ++i) {
        set_station(&s, "Name", valid_urls[i], false);
        CHECK(radio_station_valid(&s));
    }
    const char *invalid_urls[] = {
        "https://example.invalid/", "http://user@host/",  "http://host/x y",     "http://host/x#f",
        "http://host:0/",           "http://host:65536/", "http://host:123456/", "http:///x",
        "http://.host/x",           "http://host./x",     "HTTP://host/x",       "http://host:80x/",
    };
    for (size_t i = 0; i < sizeof invalid_urls / sizeof invalid_urls[0]; ++i) {
        set_station(&s, "Name", invalid_urls[i], false);
        CHECK(!radio_station_valid(&s));
    }
    radio_factory(&r);
    CHECK(!r.count && r.volume == 70);
}
