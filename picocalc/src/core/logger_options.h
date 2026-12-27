#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <string.h>

typedef struct {
    unsigned pin, count, interval_ms;
    char path[128];
} logger_options_t;

static inline const char *logger_space(const char *p) {
    while (*p == ' ' || *p == '\t')
        ++p;
    return p;
}

static inline bool logger_uint(const char **arg, unsigned max, unsigned *out) {
    const char *p = logger_space(*arg);
    if (*p < '0' || *p > '9') return false;
    unsigned n = 0;
    while (*p >= '0' && *p <= '9') {
        unsigned digit = (unsigned)(*p++ - '0');
        if (digit > max || n > (max - digit) / 10) return false;
        n = n * 10 + digit;
    }
    if (*p && *p != ' ' && *p != '\t') return false;
    *out = n;
    *arg = p;
    return true;
}

static inline bool logger_parse(const char *p, logger_options_t *opt) {
    if (!p || !opt || !logger_uint(&p, 29, &opt->pin) || !logger_uint(&p, 64, &opt->count) ||
        !opt->count || !logger_uint(&p, 5000, &opt->interval_ms) || opt->interval_ms < 100)
        return false;
    p = logger_space(p);
    size_t n = strlen(p);
    if (n < 5 || n >= sizeof opt->path || *p != '/' || p[n - 4] != '.' ||
        (p[n - 3] != 'C' && p[n - 3] != 'c') || (p[n - 2] != 'S' && p[n - 2] != 's') ||
        (p[n - 1] != 'V' && p[n - 1] != 'v'))
        return false;
    for (size_t i = 0; i < n; ++i)
        if (p[i] <= 32 || p[i] > 126) return false;
    memcpy(opt->path, p, n + 1);
    return true;
}
