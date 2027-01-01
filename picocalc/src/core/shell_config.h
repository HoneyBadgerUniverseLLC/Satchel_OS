#ifndef SHELL_CONFIG_H
#define SHELL_CONFIG_H

#include <stdbool.h>
#include <stddef.h>

bool shell_config_parse(char *line, size_t cap, bool allow_empty, char **name, char **value);

#endif // SHELL_CONFIG_H
