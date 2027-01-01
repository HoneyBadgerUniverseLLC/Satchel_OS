#include "core/remote_console.h"
#include "test_util.h"

void test_remote_console(void) {
    rcon_operation_t op = RCON_STOP;
    const char *valid[] = {"HBRC/1 1 INFO\n", "HBRC/1 2 POWER\n", "HBRC/1 3 JOBS\n",
                           "HBRC/1 4 STOP\n"};
    const rcon_operation_t expected[] = {RCON_INFO, RCON_POWER, RCON_JOBS, RCON_STOP};
    for (unsigned i = 0; i < 4; ++i) {
        CHECK(rcon_parse(valid[i], strlen(valid[i]), i + 1u, &op));
        CHECK_EQ(op, expected[i]);
    }
    const char *bad[] = {"HBRC/1 0 INFO\n",
                         "HBRC/1 01 INFO\n",
                         "HBRC/1 +1 INFO\n",
                         "HBRC/1 1 INFO\r\n",
                         "HBRC/1 1 info\n",
                         "HBRC/1 1 INFO",
                         "HBRC/1 1  INFO\n",
                         "HBRC/1 1 INFO \n",
                         "HBRC/2 1 INFO\n",
                         "HBRC/1 1 RM\n",
                         "HBRC/1 1 INFO;RM\n",
                         "HBRC/1 1 INFO /\n",
                         "HBRC/1 1 INFO\nHBRC/1 2 STOP\n",
                         "HBRC/1 65 INFO\n",
                         "HBRC/1 9999999999999 INFO\n",
                         "HBRC/1 2 INFO\n",
                         ""};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        op = RCON_STOP;
        CHECK(!rcon_parse(bad[i], strlen(bad[i]), 1u, &op));
        CHECK_EQ(op, RCON_STOP);
    }
    const char nul[] = "HBRC/1 1 IN\0O\n";
    CHECK(!rcon_parse(nul, sizeof nul - 1u, 1u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 0u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 65u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 2u, &op));
    CHECK(!rcon_parse(NULL, 0u, 1u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 1u, NULL));
    CHECK(rcon_parse("HBRC/1 64 STOP\n", strlen("HBRC/1 64 STOP\n"), 64u, &op));
    rcon_endpoint_t ep;
    CHECK(rcon_endpoint("https://192.168.1.5:8443", &ep));
    CHECK_STR_EQ(ep.host, "192.168.1.5");
    CHECK_EQ(ep.port, 8443);
    CHECK(rcon_endpoint("https://depot.example", &ep));
    CHECK_EQ(ep.port, 443);
    const char *bad_urls[] = {
        "http://host",        "https://host/?key=x", "https://user@host",    "https://host:0",
        "https://host:65536", "https://host:1x",     "https://host\r\nX: b", "https://",
        "https://host/path"};
    for (unsigned i = 0; i < sizeof bad_urls / sizeof bad_urls[0]; ++i)
        CHECK(!rcon_endpoint(bad_urls[i], &ep));
    const char *token = "0123456789abcdef0123456789abcdef";
    CHECK(rcon_token_valid(token));
    CHECK(!rcon_token_valid("0123"));
    CHECK(!rcon_token_valid(NULL));
    CHECK(!rcon_token_valid(""));
    CHECK(!rcon_token_valid("0123456789abcdef0123456789abcde"));
    CHECK(!rcon_token_valid("0123456789abcdef0123456789abcdeX"));
    CHECK(!rcon_token_valid("0123456789abcdef0123456789abcdef0"));
    char request[RCON_REQUEST_MAX];
    CHECK(rcon_request(request, sizeof request, "host", 8443, token, "HBRC/1 0 HELLO\n") > 0);
    CHECK(strstr(request, "POST /hbrc/v1/exchange HTTP/1.0\r\n") == request);
    CHECK(strstr(request, "Authorization: Bearer 0123456789abcdef0123456789abcdef\r\n") != NULL);
    CHECK(strstr(request, "Content-Length: 15\r\n") != NULL);
    CHECK(rcon_request(request, sizeof request, "host\r\n", 443, token, "HELLO\n") < 0);
    CHECK(rcon_request(request, sizeof request, "host", 443, token, "HELLO\nMORE\n") < 0);
    CHECK(rcon_request(request, 8, "host", 443, token, "HELLO\n") < 0);
    CHECK_EQ(
        rcon_response_length("HTTP/1.0 200 OK\r\nContent-Length: 14\r\nConnection: close\r\n\r\n"),
        14);
    CHECK(rcon_response_length(
              "HTTP/1.0 302 Found\r\nContent-Length: 14\r\nConnection: close\r\n\r\n") < 0);
    CHECK(rcon_response_length(
              "HTTP/1.0 200 OK\r\nContent-Length: 25\r\nConnection: close\r\n\r\n") < 0);
    CHECK(rcon_response_length("HTTP/1.0 200 OK\r\nContent-Length: 14\r\nContent-Length: "
                               "14\r\nConnection: close\r\n\r\n") < 0);
    CHECK(rcon_response_length("HTTP/1.0 200 OK\r\nContent-Length: 14\r\nTransfer-Encoding: "
                               "chunked\r\nConnection: close\r\n\r\n") < 0);
}
