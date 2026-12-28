#include "shell_config.h"
#include <string.h>

static bool space(char c) {
    return c == ' ' || c == '\t';
}
static void trim(char *start, char *end) {
    while (end > start && (space(end[-1]) || end[-1] == '\r' || end[-1] == '\n'))
        *--end = 0;
}

bool shell_config_parse(char *line, size_t cap, bool allow_empty, char **name, char **value) {
    if (name) *name = NULL;
    if (value) *value = NULL;
    if (!line || !cap || !name || !value || name == value) return false;
    char *end = memchr(line, 0, cap);
    if (!end) return false;
    trim(line, end);
    while (space(*line))
        ++line;
    if (!*line || *line == '#') return false;
    char *eq = strchr(line, '=');
    if (!eq) return false;
    *eq = 0;
    trim(line, eq);
    if (!*line) return false;
    char *v = eq + 1;
    while (space(*v))
        ++v;
    if (!*v && !allow_empty) return false;
    size_t n = strlen(v);
    if (n >= 2 && ((v[0] == '"' && v[n - 1] == '"') || (v[0] == '\'' && v[n - 1] == '\''))) {
        v[n - 1] = 0;
        ++v;
    }
    *name = line;
    *value = v;
    return true;
}
