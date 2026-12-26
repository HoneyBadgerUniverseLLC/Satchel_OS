// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "mapp.h"
#ifdef SATCHEL_NATIVE_FILE_APPS
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "core/zip_small.h"
#include "apps/native_file_apps.h"
#endif

#define ROWS 12u
#define PATH_CAP 128u
#define ENTRY_LIMIT 4096u
typedef struct {
    char alias[13];
    char label[17];
#ifdef SATCHEL_NATIVE_FILE_APPS
    char full[PATH_CAP];
    bool full_ok;
#endif
    bool directory;
    uint32_t size;
} entry_t;
typedef struct {
    char path[PATH_CAP];
    uint32_t top, selected, count, shown;
    bool error, truncated;
    entry_t entries[ROWS];
#ifdef SATCHEL_NATIVE_FILE_APPS
    entry_t marks[32];
    unsigned marked;
    char filter[32];
    unsigned kind;
#endif
} pane_t;
#ifdef SATCHEL_NATIVE_FILE_APPS
static pane_t *panes;
#else
static pane_t panes[2];
#endif

static void text(const mapp_api_t *a, int x, int y, const char *s) {
    a->display_set_cursor(x, y);
    a->display_print(s);
}
static void printable(char *dst, unsigned cap, const char *src) {
    unsigned i = 0;
    while (i + 1 < cap && src && src[i]) {
        unsigned char c = (unsigned char)src[i];
        dst[i++] = c >= 32 && c <= 126 ? (char)c : '?';
    }
    dst[i] = 0;
}
static bool alias_ok(const char *s) {
    unsigned n = 0;
    if (!s || !s[0] || s[0] == '.') return false;
    for (; s[n]; n++) {
        unsigned char c = (unsigned char)s[n];
        if (n >= 12 || c < 32 || c > 126 || c == '/' || c == ':' || c == '\\') return false;
    }
    return true;
}
#ifdef SATCHEL_NATIVE_FILE_APPS
static unsigned fold(unsigned c) {
    return c >= 'a' && c <= 'z' ? c - 32 : c;
}
static bool zip_ext(const char *n) {
    size_t z = strlen(n);
    return z >= 4 && n[z - 4] == '.' && fold(n[z - 3]) == 'Z' && fold(n[z - 2]) == 'I' &&
           fold(n[z - 1]) == 'P';
}
static bool match(const char *name, const char *query) {
    if (!*query) return true;
    if (!strpbrk(query, "*?")) {
        for (const char *p = name; *p; p++) {
            const char *q = query, *n = p;
            while (*q && *n && fold((unsigned char)*q) == fold((unsigned char)*n)) {
                q++;
                n++;
            }
            if (!*q) return true;
        }
        return false;
    }
    const char *p = name, *q = query, *star = NULL, *retry = NULL;
    while (*p) {
        if (*q == '?' || (*q && fold((unsigned char)*q) == fold((unsigned char)*p))) {
            p++;
            q++;
        } else if (*q == '*') {
            star = q++;
            retry = p;
        } else if (star) {
            q = star + 1;
            p = ++retry;
        } else
            return false;
    }
    while (*q == '*')
        q++;
    return !*q;
}
static bool visible(const pane_t *p, const char *alias, const char *name, bool dir) {
    if (p->kind == 1 && dir) return false;
    if (p->kind == 2 && !dir) return false;
    if (p->kind == 3 && (dir || (!zip_ext(alias) && (!name || !zip_ext(name))))) return false;
    return match(alias, p->filter) || (name && match(name, p->filter));
}
#endif
static void collect(const char *short_name, const char *long_name, uint32_t size, uint32_t dir,
                    void *context) {
    pane_t *p = context;
    if (!alias_ok(short_name)) return;
#ifdef SATCHEL_NATIVE_FILE_APPS
    if (!visible(p, short_name, long_name, dir != 0)) return;
#endif
    if (p->count == ENTRY_LIMIT) {
        p->truncated = true;
        return;
    }
    uint32_t index = p->count++;
    if (index < p->top || index - p->top >= ROWS) return;
    entry_t *e = &p->entries[index - p->top];
    printable(e->alias, sizeof e->alias, short_name);
    printable(e->label, sizeof e->label, long_name && long_name[0] ? long_name : short_name);
    e->directory = dir != 0;
    e->size = size;
#ifdef SATCHEL_NATIVE_FILE_APPS
    const char *full = long_name && long_name[0] ? long_name : short_name;
    unsigned n = 0;
    e->full_ok = true;
    for (; full[n] && n + 1 < sizeof e->full; n++) {
        unsigned char c = (unsigned char)full[n];
        if (c < 32 || c > 126 || c == '/' || c == '\\' || c == ':' || c == '"' || c == '*' ||
            c == '?' || c == '<' || c == '>' || c == '|')
            e->full_ok = false;
        e->full[n] = (char)c;
    }
    e->full[n] = 0;
    if (full[n] || !n || e->full[n - 1] == ' ' || e->full[n - 1] == '.') e->full_ok = false;
#endif
    p->shown++;
}
static void refresh(const mapp_api_t *a, pane_t *p) {
    p->count = p->shown = 0;
    p->truncated = false;
    p->error = a->file_list(p->path, collect, p) != 0;
    if (p->error) {
        p->count = p->shown = p->selected = p->top = 0;
        return;
    }
    if (p->selected >= p->count) {
        p->selected = p->count ? p->count - 1 : 0;
        if (p->selected < p->top) {
            p->top = p->selected;
            p->count = p->shown = 0;
            p->truncated = false;
            p->error = a->file_list(p->path, collect, p) != 0;
            if (p->error) p->count = p->shown = p->selected = p->top = 0;
        }
    }
}
static void number(char *dst, uint32_t v) {
    char reversed[10];
    unsigned n = 0;
    do {
        uint32_t q = 0, r = 0;
        for (int i = 31; i >= 0; i--) {
            r = (r << 1) | ((v >> (unsigned)i) & 1u);
            if (r >= 10) {
                r -= 10;
                q |= 1u << (unsigned)i;
            }
        }
        reversed[n++] = (char)('0' + r);
        v = q;
    } while (v);
    for (unsigned i = 0; i < n; i++)
        dst[i] = reversed[n - i - 1];
    dst[n] = 0;
}
#ifdef SATCHEL_NATIVE_FILE_APPS
static int mark_index(const pane_t *p, const entry_t *e) {
    for (unsigned i = 0; i < p->marked; i++) {
        unsigned j = 0;
        while (p->marks[i].alias[j] && p->marks[i].alias[j] == e->alias[j])
            j++;
        if (p->marks[i].alias[j] == e->alias[j]) return (int)i;
    }
    return -1;
}
static void toggle(pane_t *p) {
    if (p->error || p->selected < p->top || p->selected - p->top >= p->shown) return;
    entry_t *e = &p->entries[p->selected - p->top];
    int i = mark_index(p, e);
    if (i >= 0) p->marks[i] = p->marks[--p->marked];
    else if (p->marked < 32)
        p->marks[p->marked++] = *e;
}
#endif
static void draw(const mapp_api_t *a, unsigned active) {
    a->display_set_color(0xE7EDDB, 0x101820);
    a->display_clear();
#ifdef SATCHEL_NATIVE_FILE_APPS
    text(a, 0, 0, "BURROWS COMMANDER");
#else
    text(a, 0, 0, "BURROWS COMMANDER  |  read only");
#endif
    for (unsigned side = 0; side < 2; side++) {
        pane_t *p = &panes[side];
        int x = side ? 20 : 0;
        char title[19];
        printable(title, sizeof title, p->path);
        a->display_set_color(side == active ? 0x101820 : 0xE7EDDB,
                             side == active ? 0x80D6A0 : 0x101820);
        text(a, x, 2, title);
        for (unsigned i = 0; i < p->shown; i++) {
            entry_t *e = &p->entries[i];
            bool current = side == active && p->top + i == p->selected;
            a->display_set_color(current ? 0x101820 : 0xE7EDDB, current ? 0x80D6A0 : 0x101820);
            char mark[3] = {e->directory ? '/' : ' ', ' ', 0};
#ifdef SATCHEL_NATIVE_FILE_APPS
            if (mark_index(p, e) >= 0) mark[1] = '*';
#endif
            text(a, x, (int)i + 3, mark);
            text(a, x + 2, (int)i + 3, e->label);
        }
        a->display_set_color(0xE7EDDB, 0x101820);
        if (p->error) text(a, x, 3, "Cannot list");
        else if (!p->count)
            text(a, x, 3, "(empty)");
        if (p->truncated) text(a, x, 15, "4096 entry limit");
        else if (p->top + p->shown < p->count)
            text(a, x, 15, "More below");
    }
    pane_t *p = &panes[active];
    if (!p->error && p->selected >= p->top && p->selected - p->top < p->shown) {
        entry_t *e = &p->entries[p->selected - p->top];
        text(a, 0, 16, e->alias);
        if (e->directory) text(a, 14, 16, "Directory");
        else {
            char bytes[11];
            number(bytes, e->size);
            text(a, 14, 16, bytes);
            text(a, 25, 16, "bytes");
        }
    }
#ifndef SATCHEL_NATIVE_FILE_APPS
    text(a, 0, 17, "Tab switch  Arrows/J K move");
#endif
#ifndef SATCHEL_NATIVE_FILE_APPS
    text(a, 0, 18, "Enter dir  Backspace up  R refresh");
#endif
#ifdef SATCHEL_NATIVE_FILE_APPS
    text(a, 0, 17, "Tab  Arrows/J K  Space mark  U clear");
    text(a, 0, 18, "C copy M move Z zip V view Q exit");
    text(a, 0, 19, "F filter D type S search Enter/up");
    char filter[21];
    snprintf(filter, sizeof filter, "%s:%.14s",
             p->kind == 1   ? "Files"
             : p->kind == 2 ? "Dirs"
             : p->kind == 3 ? "ZIP"
                            : "All",
             p->filter[0] ? p->filter : "*");
    text(a, 0, 1, filter);
    if (p->marked) {
        char count[11];
        number(count, p->marked);
        text(a, 22, 1, count);
        text(a, 25, 1, "marked");
    }
#else
    text(a, 0, 19, "Q/Esc exit  No file writes");
#endif
}
static void enter_dir(pane_t *p) {
    if (p->error || p->selected < p->top || p->selected - p->top >= p->shown) return;
    entry_t *e = &p->entries[p->selected - p->top];
    if (!e->directory) return;
    unsigned n = 0, m = 0;
    while (p->path[n])
        n++;
    while (e->alias[m])
        m++;
    unsigned slash = n > 1 ? 1u : 0u;
    if (n + slash + m >= PATH_CAP) return;
    if (slash) p->path[n++] = '/';
    for (unsigned i = 0; i <= m; i++)
        p->path[n + i] = e->alias[i];
    p->top = p->selected = 0;
}
static void parent(pane_t *p) {
    unsigned n = 0;
    while (p->path[n])
        n++;
    while (n > 1 && p->path[n - 1] != '/')
        n--;
    p->path[n > 1 ? n - 1 : 1] = 0;
    p->selected = p->top = 0;
}
#ifdef SATCHEL_NATIVE_FILE_APPS
static bool joined(char *dst, const char *dir, const char *name) {
    unsigned n = 0, m = 0;
    while (dir[n])
        n++;
    while (name[m])
        m++;
    unsigned slash = n > 1 ? 1u : 0u;
    if (!m || n + slash + m >= PATH_CAP) return false;
    for (unsigned i = 0; i < n; i++)
        dst[i] = dir[i];
    if (slash) dst[n++] = '/';
    for (unsigned i = 0; i <= m; i++)
        dst[n + i] = name[i];
    return true;
}
static void transfer(const mapp_api_t *a, unsigned active, bool move) {
    pane_t *p = &panes[active], *other = &panes[active ^ 1u];
    if (p->error || other->error || p->selected < p->top || p->selected - p->top >= p->shown)
        return;
    unsigned count = p->marked ? p->marked : 1;
    char src[PATH_CAP], dst[PATH_CAP], num[11];
    a->display_clear();
    a->display_print(move ? "MOVE selected items\n" : "COPY selected items\n");
    number(num, count);
    a->display_print(num);
    a->display_print(" item(s) to: ");
    a->display_print(other->path);
    a->display_print(
        "\nDirectories recursive. Never overwrite.\nY confirm; Q/Esc stops after current check.\n");
    int key = a->keyboard_read();
    if (key != 'y' && key != 'Y') return;
    unsigned completed = 0;
    for (unsigned i = 0; i < count; i++) {
        entry_t *e = p->marked ? &p->marks[i] : &p->entries[p->selected - p->top];
        if (!e->full_ok || !joined(src, p->path, e->alias) || !joined(dst, other->path, e->full)) {
            a->display_print("Unsupported path/name.\n");
            break;
        }
        native_file_progress(a, "Items", i, count);
        bool ok = false;
        const char *status = native_file_transfer(src, dst, move, e->directory, &ok);
        if (!ok) {
            a->display_print(status);
            a->display_print("\n");
            break;
        }
        completed++;
    }
    native_file_progress(a, "Items", completed, count);
    number(num, completed);
    a->display_print(num);
    a->display_print(" item(s) verified.\nAny key: back\n");
    (void)a->keyboard_read();
    p->marked = other->marked = 0;
    refresh(a, p);
    refresh(a, other);
}
static entry_t *current(pane_t *p) {
    return !p->error && p->selected >= p->top && p->selected - p->top < p->shown
               ? &p->entries[p->selected - p->top]
               : NULL;
}
static void reset_view(const mapp_api_t *a, pane_t *p) {
    p->marked = 0;
    p->top = p->selected = 0;
    refresh(a, p);
}
static void filter_prompt(const mapp_api_t *a, pane_t *p) {
    if (!a->keyboard_read_line) return;
    char query[32] = {0};
    a->display_clear();
    int32_t n = a->keyboard_read_line("Name/alias (* ? or text; blank=all): ", query, sizeof query);
    query[31] = 0;
    if (n < 0 || n >= 31) return;
    strcpy(p->filter, query);
    reset_view(a, p);
}
typedef struct {
    char path[PATH_CAP], label[32];
} hit_t;
typedef struct {
    hit_t *hits;
    const char *query;
    unsigned count, visited;
    bool limited, cancelled, error;
} search_t;
typedef struct {
    unsigned target, seen;
    bool found, dir;
    char alias[13], name[128];
} candidate_t;
static void search_collect(const char *alias, const char *name, uint32_t size, uint32_t dir,
                           void *ctx) {
    (void)size;
    candidate_t *c = ctx;
    if (!alias_ok(alias) || c->seen++ != c->target) return;
    c->found = true;
    c->dir = dir != 0;
    strcpy(c->alias, alias);
    printable(c->name, sizeof c->name, name && *name ? name : alias);
}
static void search_walk(const mapp_api_t *a, const char *root, search_t *s, unsigned depth) {
    if (depth >= 8) {
        s->limited = true;
        return;
    }
    for (unsigned i = 0;; i++) {
        if (s->count >= 64 || s->visited >= 4096) {
            s->limited = true;
            return;
        }
        if (a->yield) a->yield();
        if (a->keyboard_try_read) {
            int k = a->keyboard_try_read();
            if (k == 'q' || k == 'Q' || k == 27 || k == 3) {
                s->cancelled = true;
                return;
            }
        }
        candidate_t c = {.target = i};
        if (a->file_list(root, search_collect, &c)) {
            s->error = true;
            return;
        }
        if (!c.found) return;
        s->visited++;
        if (!(s->visited & 63u)) {
            char line[40];
            snprintf(line, sizeof line, "Scanned %u entries...", s->visited);
            text(a, 0, 16, line);
        }
        char path[PATH_CAP];
        if (!joined(path, root, c.alias)) {
            s->limited = true;
            continue;
        }
        if (match(c.alias, s->query) || match(c.name, s->query)) {
            hit_t *h = &s->hits[s->count++];
            strcpy(h->path, path);
            printable(h->label, sizeof h->label, c.name);
        }
        if (c.dir) search_walk(a, path, s, depth + 1);
        if (s->count >= 64 || s->visited >= 4096) s->limited = true;
        if (s->cancelled || s->count >= 64 || s->visited >= 4096) return;
    }
}
static void search(const mapp_api_t *a, pane_t *p) {
    if (!a->keyboard_read_line) return;
    char query[32] = {0};
    a->display_clear();
    int32_t n = a->keyboard_read_line("Find in tree (* ? or text): ", query, sizeof query);
    query[31] = 0;
    if (n <= 0 || n >= 31) return;
    search_t s = {.hits = calloc(64, sizeof(hit_t)), .query = query};
    if (!s.hits) {
        a->display_print("Not enough RAM.\n");
        (void)a->keyboard_read();
        return;
    }
    a->display_print("Searching... Q/Esc cancels.\n");
    search_walk(a, p->path, &s, 0);
    unsigned selected = 0, top = 0;
    for (;;) {
        a->display_clear();
        char title[41];
        snprintf(title, sizeof title, "Search: %u results%s", s.count,
                 s.cancelled            ? " (cancelled)"
                 : s.limited || s.error ? " (partial)"
                                        : "");
        text(a, 0, 0, title);
        text(a, 0, 1, "Enter locate; J/K move; Q back");
        for (unsigned i = top; i < s.count && i < top + 12; i++) {
            char line[41];
            snprintf(line, sizeof line, "%c %.37s", i == selected ? '>' : ' ', s.hits[i].label);
            text(a, 0, (int)(i - top + 2), line);
        }
        if (s.count) text(a, 0, 14, s.hits[selected].path);
        int k = a->keyboard_read();
        if (k == 'q' || k == 'Q' || k == 27 || k == 3) break;
        if ((k == 'j' || k == 'J' || k == 0xb4) && selected + 1 < s.count) selected++;
        if ((k == 'k' || k == 'K' || k == 0xb5) && selected) selected--;
        if (selected < top) top = selected;
        if (selected >= top + 12) top = selected - 11;
        if ((k == 13 || k == 10) && s.count) {
            char *slash = strrchr(s.hits[selected].path, '/');
            strcpy(p->filter, slash + 1);
            p->kind = 0;
            if (slash == s.hits[selected].path) slash[1] = 0;
            else
                *slash = 0;
            strcpy(p->path, s.hits[selected].path);
            reset_view(a, p);
            break;
        }
    }
    free(s.hits);
}
typedef struct {
    char path[128], filter[32];
    unsigned kind;
} saved_pane_t;
static void suspend(saved_pane_t save[2]) {
    for (unsigned i = 0; i < 2; i++) {
        strcpy(save[i].path, panes[i].path);
        strcpy(save[i].filter, panes[i].filter);
        save[i].kind = panes[i].kind;
    }
    free(panes);
    panes = NULL;
}
static bool resume(const mapp_api_t *a, const saved_pane_t save[2]) {
    panes = calloc(2, sizeof(*panes));
    if (!panes) {
        a->display_print("Not enough RAM to restore panes.\n");
        return false;
    }
    for (unsigned i = 0; i < 2; i++) {
        strcpy(panes[i].path, save[i].path);
        strcpy(panes[i].filter, save[i].filter);
        panes[i].kind = save[i].kind;
        refresh(a, &panes[i]);
    }
    return true;
}
static bool archive_action(const mapp_api_t *a, unsigned active, bool pack) {
    pane_t *p = &panes[active], *other = &panes[active ^ 1u];
    entry_t *e = current(p);
    if (!e || other->error || !a->keyboard_read_line || !a->file_open || !a->file_read ||
        !a->file_close || !a->keyboard_try_read || !a->yield)
        return true;
    char src[128], dst[128];
    saved_pane_t save[2];
    if (!pack) {
        if (e->directory || !zip_ext(e->full) || !joined(src, p->path, e->alias)) return true;
        suspend(save);
        native_zip_browser(a, src, save[active ^ 1u].path);
        return resume(a, save);
    }
    unsigned count = p->marked ? p->marked : 1;
    native_zip_source_t *items = calloc(count, sizeof(*items));
    if (!items) return true;
    for (unsigned i = 0; i < count; i++) {
        e = p->marked ? &p->marks[i] : current(p);
        if (!e || !e->full_ok) {
            free(items);
            return true;
        }
        strcpy(items[i].name, e->full);
        items[i].directory = e->directory;
        items[i].size = e->size;
    }
    char name[128] = {0};
    a->display_clear();
    a->display_print("New ZIP in opposite pane:\n");
    a->display_print(other->path);
    a->display_print("\n");
    int32_t n = a->keyboard_read_line("Archive name (.zip): ", name, sizeof name);
    name[127] = 0;
    if (n <= 0 || n >= 127 || !zip_ext(name) ||
        !zip_safe_name((const uint8_t *)name, (uint32_t)n, true) ||
        !joined(dst, other->path, name)) {
        free(items);
        return true;
    }
    suspend(save);
    native_zip_pack_selection(a, save[active].path, dst, items, count);
    free(items);
    a->display_print("Any key: back\n");
    (void)a->keyboard_read();
    return resume(a, save);
}
#define mapp_main satchel_commander_main
#endif
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
    (void)argc;
    (void)argv;
    const uint32_t need = MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_FILES;
    if (!a || a->version < 2 || a->size < sizeof(*a) || !a->capabilities ||
        (a->capabilities() & need) != need || !a->display_clear || !a->display_set_cursor ||
        !a->display_print || !a->display_set_color || !a->display_columns || !a->display_rows ||
        !a->keyboard_read || !a->file_list)
        return -1;
    if (a->display_columns() < 40 || a->display_rows() < 20) return -1;
#ifdef SATCHEL_NATIVE_FILE_APPS
    panes = calloc(2u, sizeof(*panes));
    if (!panes) {
        a->display_print("Not enough RAM for Commander.\n");
        return -1;
    }
#endif
    for (unsigned i = 0; i < 2; i++) {
        panes[i].path[0] = '/';
        panes[i].path[1] = 0;
#ifdef SATCHEL_NATIVE_FILE_APPS
        if(argc==2&&argv&&argv[i]&&argv[i][0]=='/'&&strlen(argv[i])<PATH_CAP)
            strcpy(panes[i].path,argv[i]);
#endif
        panes[i].top = panes[i].selected = 0;
#ifdef SATCHEL_NATIVE_FILE_APPS
        panes[i].marked = 0;
#endif
        refresh(a, &panes[i]);
    }
    unsigned active = 0;
    for (;;) {
        draw(a, active);
        pane_t *p = &panes[active];
        int k = a->keyboard_read();
        if (k == 'q' || k == 'Q' || k == 27 || k == 3) break;
#ifdef SATCHEL_NATIVE_FILE_APPS
        if (k == 'f' || k == 'F') {
            filter_prompt(a, p);
            continue;
        }
        if (k == 'd' || k == 'D') {
            p->kind = (p->kind + 1) % 4;
            reset_view(a, p);
            continue;
        }
        if (k == 's' || k == 'S') {
            search(a, p);
            continue;
        }
        if (k == 'z' || k == 'Z' || k == 'v' || k == 'V') {
            if (!archive_action(a, active, k == 'z' || k == 'Z')) break;
            continue;
        }
        if ((k == 13 || k == 10) && current(p) && !current(p)->directory &&
            zip_ext(current(p)->full)) {
            if (!archive_action(a, active, false)) break;
            continue;
        }
        if (k == ' ') {
            toggle(p);
            continue;
        }
        if (k == 'u' || k == 'U') {
            p->marked = 0;
            continue;
        }
        if (k == 'c' || k == 'C' || k == 'm' || k == 'M') {
            transfer(a, active, k == 'm' || k == 'M');
            continue;
        }
#endif
        if (k == 9) {
            active ^= 1u;
            continue;
        }
        uint32_t old_top = p->top;
        if (k == 0xB5 || k == 'k' || k == 'K') {
            if (p->selected) p->selected--;
            if (p->selected < p->top) p->top = p->selected;
        } else if (k == 0xB4 || k == 'j' || k == 'J') {
            if (p->selected + 1 < p->count) p->selected++;
            if (p->selected >= p->top + ROWS) p->top = p->selected - ROWS + 1;
        } else if (k == 13 || k == 10) {
#ifdef SATCHEL_NATIVE_FILE_APPS
            p->marked = 0;
            p->filter[0] = 0;
            p->kind = 0;
#endif
            enter_dir(p);
            refresh(a, p);
            continue;
        } else if (k == 8 || k == 127) {
#ifdef SATCHEL_NATIVE_FILE_APPS
            p->marked = 0;
            p->filter[0] = 0;
            p->kind = 0;
#endif
            parent(p);
            refresh(a, p);
            continue;
        } else if (k == 'r' || k == 'R') {
#ifdef SATCHEL_NATIVE_FILE_APPS
            p->marked = 0;
#endif
            refresh(a, p);
            continue;
        } else
            continue;
        if (p->top != old_top) refresh(a, p);
    }
    a->display_clear();
#ifdef SATCHEL_NATIVE_FILE_APPS
    free(panes);
    panes = NULL;
#endif
    return 0;
}
