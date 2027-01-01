#include "shell_alias.h"
#include <stdio.h>
#include <string.h>

#define ALIAS_NAME_SZ 16
#define LINE_BUF 256

static bool alias_expand_line(const shell_vars_t *aliases, char *line, size_t line_sz) {
    char first[ALIAS_NAME_SZ] = {0};
    char *s = line;
    while (*s == ' ' || *s == '\t')
        ++s;
    if (!s || !*s) return false;

    size_t i = 0;
    while (s[i] && s[i] != ' ' && s[i] != '\t' && i + 1 < sizeof first) {
        first[i] = s[i];
        i++;
    }
    first[i] = '\0';

    const char *value = shell_vars_lookup(aliases, first);
    if (!value) return false;

    const char *rest = s + i;
    while (*rest == ' ' || *rest == '\t')
        rest++;

    char expanded[LINE_BUF];
    if (*rest) snprintf(expanded, sizeof expanded, "%s %s", value, rest);
    else
        snprintf(expanded, sizeof expanded, "%s", value);

    if (strcmp(expanded, line) == 0) return false;
    size_t n = strlen(expanded);
    if (n >= line_sz) n = line_sz - 1;
    memcpy(line, expanded, n);
    line[n] = 0;
    return true;
}

bool shell_alias_expand_once(const shell_vars_t *aliases, char *line, size_t line_sz) {
    if (!aliases || !line || line_sz == 0) return false;

    // Ensure there's a NUL terminator within the buffer
    if (memchr(line, '\0', line_sz) == NULL) return false;

    return alias_expand_line(aliases, line, line_sz);
}

void shell_alias_expand(const shell_vars_t *aliases, char *line, size_t line_sz) {
    if (!aliases || !line || line_sz == 0) return;

    // Ensure there's a NUL terminator within the buffer
    if (memchr(line, '\0', line_sz) == NULL) return;

    for (int depth = 0; depth < 8; depth++) {
        if (!alias_expand_line(aliases, line, line_sz)) break;
    }
}
