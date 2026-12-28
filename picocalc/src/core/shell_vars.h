#pragma once

#include <stdbool.h>
#include <stddef.h>

#define SHELL_VARS_MAX 16
#define SHELL_VARS_NAME_MAX 16
#define SHELL_VARS_VALUE_MAX 256

typedef struct {
    bool used;
    char name[SHELL_VARS_NAME_MAX];
    char value[SHELL_VARS_VALUE_MAX];
} shell_var_entry_t;

/* Zero-initialize before use. No allocations or shared state. */
typedef struct {
    shell_var_entry_t entries[SHELL_VARS_MAX];
} shell_vars_t;

/* Returned pointers remain valid until the corresponding slot is changed. */
const char *shell_vars_lookup(const shell_vars_t *vars, const char *name);
const shell_var_entry_t *shell_vars_at(const shell_vars_t *vars, size_t index);
bool shell_vars_set(shell_vars_t *vars, const char *name, const char *value);
bool shell_vars_unset(shell_vars_t *vars, const char *name);
