#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <stdio.h>

/* Callers must authenticate the transport and
 * session BEFORE parsing. Never dispatch text through RASH. */
#define RCON_FRAME_MAX 24u
#define RCON_SESSION_MAX_REQUESTS 64u

typedef enum { RCON_INFO, RCON_POWER, RCON_JOBS, RCON_STOP } rcon_operation_t;

/* Exact ASCII frame: HBRC/1 SEQUENCE OP\n. No arguments, whitespace
 * variations, multiple frames, or arbitrary commands are accepted.
 * Sequence starts at 1 and is strictly increasing, without wrap. The
 * caller owns the session, advancing it only after authentication. */
static inline bool rcon_parse(const char *frame, size_t len, unsigned expected,
                              rcon_operation_t *out) {
    const char prefix[] = "HBRC/1 ";
    size_t i = sizeof prefix - 1u;
    if (!frame || !out || expected < 1u || expected > RCON_SESSION_MAX_REQUESTS || len < i + 4u ||
        len > RCON_FRAME_MAX || memcmp(frame, prefix, i) != 0 || frame[len - 1u] != '\n' ||
        frame[i] < '1' || frame[i] > '9')
        return false;
    unsigned seq = 0;
    while (i < len && frame[i] >= '0' && frame[i] <= '9') {
        seq = seq * 10u + (unsigned)(frame[i] - '0');
        ++i;
        if (seq > RCON_SESSION_MAX_REQUESTS) return false;
    }
    if (seq != expected || i >= len - 1u || frame[i] != ' ') return false;
    ++i;
    size_t n = len - 1u - i;
    if (n == 4u && memcmp(frame + i, "INFO", n) == 0) *out = RCON_INFO;
    else if (n == 5u && memcmp(frame + i, "POWER", n) == 0)
        *out = RCON_POWER;
    else if (n == 4u && memcmp(frame + i, "JOBS", n) == 0)
        *out = RCON_JOBS;
    else if (n == 4u && memcmp(frame + i, "STOP", n) == 0)
        *out = RCON_STOP;
    else
        return false;
    return true;
}

#define RCON_TOKEN_LEN 32u
#define RCON_REPORT_MAX 160u
#define RCON_REQUEST_MAX 512u
#define RCON_EXCHANGE_MS 10000u
#define RCON_SESSION_MS 180000u
#define RCON_PATH "/hbrc/v1/exchange"

typedef struct {
    char host[128];
    uint16_t port;
} rcon_endpoint_t;

/* No arbitrary URL path, userinfo, percent encoding, query, or control
 * characters. The endpoint always uses the fixed authenticated POST path. */
static inline bool rcon_endpoint(const char *url, rcon_endpoint_t *out) {
    if (!url || !out || strncmp(url, "https://", 8) != 0) return false;
    const char *p = url + 8;
    rcon_endpoint_t ep = {.port = 443};
    size_t n = 0;
    while (*p && *p != ':') {
        char c = *p++;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
              c == '.' || c == '-') ||
            n >= sizeof ep.host - 1u)
            return false;
        ep.host[n++] = c;
    }
    if (!n || ep.host[0] == '.' || ep.host[n - 1u] == '.') return false;
    if (*p == ':') {
        ++p;
        unsigned port = 0, digits = 0;
        while (*p >= '0' && *p <= '9') {
            if (++digits > 5u) return false;
            port = port * 10u + (unsigned)(*p++ - '0');
        }
        if (!digits || !port || port > 65535u) return false;
        ep.port = (uint16_t)port;
    }
    if (*p) return false;
    *out = ep;
    return true;
}

static inline bool rcon_hex(char c) {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f');
}

static inline bool rcon_token_valid(const char *token) {
    if (!token) return false;
    size_t n = 0;
    for (; *token; ++token) {
        if (n == RCON_TOKEN_LEN || !rcon_hex(*token)) return false;
        ++n;
    }
    return n == RCON_TOKEN_LEN;
}

/* Report generated locally, never taken from an arbitrary shell command.
 * Validate again at the transport boundary; no header injection. */
static inline int rcon_request(char *out, size_t cap, const char *host, uint16_t port,
                               const char *token, const char *report) {
    if (!out || !cap || !host || !report || !rcon_token_valid(token) || !port) return -1;
    size_t n = 0;
    while (host[n]) {
        char c = host[n];
        if (n >= 127u || !((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                           (c >= '0' && c <= '9') || c == '.' || c == '-'))
            return -1;
        ++n;
    }
    if (!n) return -1;
    size_t len = strlen(report);
    if (len < 2u || len > RCON_REPORT_MAX || report[len - 1u] != '\n') return -1;
    for (size_t i = 0; i < len - 1u; ++i)
        if (report[i] < ' ' || report[i] > '~') return -1;
    int count = snprintf(out, cap,
                         "POST " RCON_PATH " HTTP/1.0\r\nHost: %s:%u\r\n"
                         "Authorization: Bearer %s\r\nContent-Type: text/plain\r\n"
                         "Content-Length: %u\r\nConnection: close\r\n\r\n%s",
                         host, (unsigned)port, token, (unsigned)len, report);
    return count > 0 && (size_t)count < cap ? count : -1;
}

/* The bundled host emits one canonical HTTP/1.0 header. Require exact
 * framing, no ambiguous duplicate length, redirects or transfer encoding.
 * The TLS layer also requires authenticated close_notify and exact body size. */
static inline int rcon_response_length(const char *header) {
    static const char prefix[] = "HTTP/1.0 200 OK\r\nContent-Length: ";
    static const char suffix[] = "\r\nConnection: close\r\n\r\n";
    if (!header || strncmp(header, prefix, sizeof prefix - 1u) != 0) return -1;
    const char *p = header + sizeof prefix - 1u;
    unsigned len = 0;
    if (*p < '1' || *p > '9') return -1;
    while (*p >= '0' && *p <= '9') {
        len = len * 10u + (unsigned)(*p++ - '0');
        if (len > RCON_FRAME_MAX) return -1;
    }
    return strcmp(p, suffix) == 0 ? (int)len : -1;
}
