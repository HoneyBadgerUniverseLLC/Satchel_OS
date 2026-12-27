#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Staged protocol codec only. Callers must authenticate the transport and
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
