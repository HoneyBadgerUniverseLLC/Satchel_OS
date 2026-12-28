#pragma once

#include <stdbool.h>
#include <stddef.h>
#include "shell_vars.h"

bool shell_config_save(const shell_vars_t *table, char *buf, size_t cap, size_t *len);
