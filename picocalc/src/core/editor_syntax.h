#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <string.h>

/* Cosmetic, bounded source lexer; no document changes or allocations. */
typedef enum { SYN_PLAIN, SYN_BASIC, SYN_C, SYN_FORTH, SYN_PILOT } syntax_lang_t;
typedef enum { SYN_TEXT, SYN_KEY, SYN_NUMBER, SYN_STRING, SYN_COMMENT } syntax_role_t;

static inline char syntax_lower(char c) {
    return c >= 'A' && c <= 'Z' ? (char)(c + 'a' - 'A') : c;
}

static inline bool syntax_equal(const char *s, size_t n, const char *word, bool fold) {
    if (strlen(word) != n) return false;
    for (size_t i = 0; i < n; ++i)
        if ((fold ? syntax_lower(s[i]) : s[i]) != word[i]) return false;
    return true;
}

static inline syntax_lang_t syntax_language(const char *path) {
    const char *ext = strrchr(path, '.');
    if (!ext) return SYN_PLAIN;
    size_t n = strlen(ext);
    if (syntax_equal(ext, n, ".bas", true)) return SYN_BASIC;
    if (syntax_equal(ext, n, ".tc", true) || syntax_equal(ext, n, ".c", true) ||
        syntax_equal(ext, n, ".h", true))
        return SYN_C;
    if (syntax_equal(ext, n, ".fth", true) || syntax_equal(ext, n, ".forth", true))
        return SYN_FORTH;
    if (syntax_equal(ext, n, ".pil", true) || syntax_equal(ext, n, ".pilot", true))
        return SYN_PILOT;
    return SYN_PLAIN;
}

static inline bool syntax_digit(char c) {
    return c >= '0' && c <= '9';
}

static inline bool syntax_word(char c) {
    c = syntax_lower(c);
    return (c >= 'a' && c <= 'z') || c == '_' || syntax_digit(c);
}

static inline bool syntax_keyword(syntax_lang_t lang, const char *s, size_t n) {
    const char *words = lang == SYN_BASIC ? "print input let if then else goto gosub return for to "
                                            "step next rem end stop dim and or not while wend run "
                        : lang == SYN_C
                            ? "int char void float double if else while for do return break "
                              "continue switch case default const unsigned long short struct "
                            : "dup drop swap over rot if else then begin until while repeat do "
                              "loop variable constant emit cr : ; . .s ";
    while (*words) {
        const char *end = strchr(words, ' ');
        if (!end) break;
        if ((size_t)(end - words) == n) {
            size_t i = 0;
            while (i < n && (lang == SYN_C ? s[i] : syntax_lower(s[i])) == words[i])
                ++i;
            if (i == n) return true;
        }
        words = end + 1;
    }
    return false;
}

/* Color the visible slice, scanning from line start for clipped tokens.
   The block flag carries C block comments across lines. A NULL roles
   pointer scans only for block state (e.g. lines above the viewport). */
static inline void syntax_line(syntax_lang_t lang, const char *s, size_t n, size_t left,
                               uint8_t *roles, size_t width, bool *block) {
    if (roles) memset(roles, SYN_TEXT, width);
    if (lang == SYN_PLAIN) return;
    size_t p = 0;
    if (lang == SYN_PILOT) {
        while (p < n && (s[p] == ' ' || s[p] == '\t'))
            ++p;
        size_t start = p;
        if (n - p >= 3 && s[p] == '%' && s[p + 2] == ':') p += 3;
        while (n - p >= 2 && s[p + 1] == ':' && (s[p] == 'Y' || s[p] == 'N'))
            p += 2;
        if (n - p >= 2 && s[p + 1] == ':' && s[p] && strchr("TAMBZJURCXQE", s[p])) p += 2;
        if (roles)
            for (size_t i = start; i < p; ++i)
                if (i >= left && i - left < width) roles[i - left] = SYN_KEY;
        return;
    }
    while (p < n) {
        size_t start = p;
        syntax_role_t role = SYN_TEXT;
        char c = s[p], next = p + 1 < n ? s[p + 1] : '\0';
        if (lang == SYN_C && (*block || (c == '/' && next == '*'))) {
            role = SYN_COMMENT;
            if (!*block) {
                *block = true;
                p += 2;
            }
            while (p < n) {
                if (n - p >= 2 && s[p] == '*' && s[p + 1] == '/') {
                    p += 2;
                    *block = false;
                    break;
                }
                ++p;
            }
        } else if ((lang == SYN_C && c == '/' && next == '/') || (lang == SYN_BASIC && c == '\'') ||
                   (lang == SYN_FORTH && c == '\\')) {
            role = SYN_COMMENT;
            p = n;
        } else if (lang == SYN_FORTH && c == '(' && (next == ' ' || next == '\t' || !next)) {
            role = SYN_COMMENT;
            ++p;
            while (p < n && s[p] != ')')
                ++p;
            if (p < n) ++p;
        } else if (c == '"' || (lang == SYN_C && c == '\'') ||
                   (lang == SYN_FORTH && (c == '.' || syntax_lower(c) == 's') && next == '"')) {
            role = SYN_STRING;
            char quote = c == '\'' ? '\'' : '"';
            p += c == quote ? 1u : 2u;
            while (p < n) {
                char q = s[p++];
                if (lang == SYN_C && q == '\\' && p < n) ++p;
                else if (q == quote)
                    break;
            }
        } else if (syntax_digit(c)) {
            role = SYN_NUMBER;
            do {
                ++p;
            } while (p < n && (syntax_word(s[p]) || s[p] == '.'));
        } else if (syntax_word(c) || (lang == SYN_FORTH && c != ' ' && c != '\t')) {
            ++p;
            if (lang == SYN_FORTH)
                while (p < n && s[p] != ' ' && s[p] != '\t')
                    ++p;
            else
                while (p < n && syntax_word(s[p]))
                    ++p;
            if (lang == SYN_BASIC && syntax_equal(s + start, p - start, "rem", true)) {
                role = SYN_COMMENT;
                p = n;
            } else if (syntax_keyword(lang, s + start, p - start))
                role = SYN_KEY;
        } else
            ++p;
        if (roles && role != SYN_TEXT)
            for (size_t i = start; i < p; ++i)
                if (i >= left && i - left < width) roles[i - left] = (uint8_t)role;
    }
}
