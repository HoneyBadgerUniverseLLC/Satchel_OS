#pragma once

#include "shell_vars.h"
#include <stdbool.h>
#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

/**
 * Expand aliases in a line once.
 *
 * @param aliases The shell variables table containing aliases (NAME=VALUE)
 * @param line The input/output line to expand (modified in place)
 * @param line_sz Size of the line buffer (must be > 0)
 * @return true if expansion occurred, false otherwise
 */
bool shell_alias_expand_once(const shell_vars_t *aliases, char *line, size_t line_sz);

/**
 * Expand aliases in a line with depth limit to prevent infinite recursion.
 *
 * @param aliases The shell variables table containing aliases (NAME=VALUE)
 * @param line The input/output line to expand (modified in place)
 * @param line_sz Size of the line buffer (must be > 0)
 */
void shell_alias_expand(const shell_vars_t *aliases, char *line, size_t line_sz);

#ifdef __cplusplus
}
#endif
