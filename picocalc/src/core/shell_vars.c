#include "shell_vars.h"

#include <string.h>

/* Match the shell's historical truncation and NUL-termination semantics. */
static void bounded_copy(char *dst, size_t cap, const char *src) {
    size_t n = 0;
    if (src) {
        while (n + 1 < cap && src[n])
            ++n;
        memmove(dst, src, n);
    }
    dst[n] = '\0';
}

const shell_var_entry_t *shell_vars_at(const shell_vars_t *vars, size_t index) {
    if (!vars || index >= SHELL_VARS_MAX || !vars->entries[index].used) return NULL;
    return &vars->entries[index];
}

const char *shell_vars_lookup(const shell_vars_t *vars, const char *name) {
    if (!vars || !name || !*name) return NULL;
    for (size_t i = 0; i < SHELL_VARS_MAX; ++i) {
        const shell_var_entry_t *entry = shell_vars_at(vars, i);
        if (entry && strcmp(entry->name, name) == 0) return entry->value;
    }
    return NULL;
}

bool shell_vars_set(shell_vars_t *vars, const char *name, const char *value) {
    if (!vars || !name || !*name) return false;
    shell_var_entry_t *slot = NULL;
    for (size_t i = 0; i < SHELL_VARS_MAX; ++i) {
        shell_var_entry_t *entry = &vars->entries[i];
        if (entry->used && strcmp(entry->name, name) == 0) {
            slot = entry;
            break;
        }
        if (!entry->used && !slot) slot = entry;
    }
    if (!slot) return false;
    bounded_copy(slot->name, sizeof slot->name, name);
    bounded_copy(slot->value, sizeof slot->value, value);
    slot->used = true;
    return true;
}

bool shell_vars_unset(shell_vars_t *vars, const char *name) {
    if (!vars || !name || !*name) return false;
    for (size_t i = 0; i < SHELL_VARS_MAX; ++i) {
        shell_var_entry_t *entry = &vars->entries[i];
        if (entry->used && strcmp(entry->name, name) == 0) {
            entry->used = false;
            return true;
        }
    }
    return false;
}
