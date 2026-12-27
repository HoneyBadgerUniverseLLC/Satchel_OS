#pragma once
#include "core/editor_syntax.h"

#include <stdbool.h>
#include <stddef.h>
#include <string.h>

/* Only leaf names are accepted; callers use an existing directory. */
static inline bool project_leaf_valid(const char *name) {
    if (!name || !*name || *name == ' ' || *name == '.') return false;
    size_t n = strlen(name);
    if (name[n - 1] == ' ' || name[n - 1] == '.') return false;
    for (size_t i = 0; i < n; ++i) {
        unsigned char c = (unsigned char)name[i];
        if (c < 32 || c > 126 || strchr("/\\:*?\"<>|", c)) return false;
    }
    return true;
}

/* Prefer a same-language FAT alias (no truncation risk); when an alias
   changes the extension, retain the whole validated long leaf or refuse. */
static inline const char *project_source_name(const char *short_name, const char *long_name,
                                              size_t display_cap) {
    const char *display = long_name && *long_name ? long_name : short_name;
    if (!project_leaf_valid(display)) return NULL;
    syntax_lang_t lang = syntax_language(display);
    if (lang == SYN_PLAIN) return NULL;
    if (project_leaf_valid(short_name) && syntax_language(short_name) == lang) return short_name;
    if (strlen(display) < display_cap) return display;
    return NULL;
}

static inline bool project_join(const char *directory, const char *leaf, char *out, size_t cap) {
    if (!directory || *directory != '/' || !project_leaf_valid(leaf) || !out || !cap) return false;
    size_t dir_len = strlen(directory), name_len = strlen(leaf);
    bool slash = directory[dir_len - 1] != '/';
    if (dir_len >= cap || name_len >= cap - dir_len || (slash && name_len + 1 >= cap - dir_len))
        return false;
    memcpy(out, directory, dir_len + 1);
    if (slash) out[dir_len++] = '/';
    memcpy(out + dir_len, leaf, name_len + 1);
    return true;
}
