#include "shell_config_save.h"
#include <string.h>

bool shell_config_save(const shell_vars_t *table, char *buf, size_t cap, size_t *len) {
    if (len) *len = 0;
    if (!table || !buf || !cap || !len) return false;
    size_t pos = 0;
    buf[0] = 0;
    for (size_t i = 0; i < SHELL_VARS_MAX; ++i) {
        const shell_var_entry_t *e = shell_vars_at(table, i);
        if (!e) continue;
        size_t n = strlen(e->name), v = strlen(e->value);
        if (n + v + 2 >= cap - pos) return false;
        memcpy(buf + pos, e->name, n);
        pos += n;
        buf[pos++] = '=';
        memcpy(buf + pos, e->value, v);
        pos += v;
        buf[pos++] = '\n';
        buf[pos] = 0;
    }
    *len = pos;
    return true;
}
