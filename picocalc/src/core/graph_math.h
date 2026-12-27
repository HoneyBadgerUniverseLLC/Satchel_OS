#pragma once

#include <ctype.h>
#include <math.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* GraphLab is separate from the legacy integer evaluator. Bound both input
   length and recursive nesting; reject non-finite results and unknown names. */
typedef struct {
    const char *p;
    double x;
    bool ok;
} graph_parser_t;

static inline void graph_spaces(graph_parser_t *s) {
    while (isspace((unsigned char)*s->p))
        ++s->p;
}

static inline double graph_sum(graph_parser_t *s, unsigned depth);

static inline double graph_factor(graph_parser_t *s, unsigned depth) {
    graph_spaces(s);
    if (!s->ok || depth >= 16) {
        s->ok = false;
        return 0;
    }
    char c = *s->p;
    if (c == '+' || c == '-') {
        ++s->p;
        double v = graph_factor(s, depth + 1);
        return c == '-' ? -v : v;
    }
    if (c == '(') {
        ++s->p;
        double v = graph_sum(s, depth + 1);
        graph_spaces(s);
        if (*s->p == ')') ++s->p;
        else
            s->ok = false;
        return v;
    }
    if (isdigit((unsigned char)c) || c == '.') {
        char *end;
        double v = strtod(s->p, &end);
        if (end == s->p || !isfinite(v)) s->ok = false;
        s->p = end;
        return v;
    }
    if (isalpha((unsigned char)c)) {
        const char *start = s->p;
        while (isalpha((unsigned char)*s->p))
            ++s->p;
        size_t n = (size_t)(s->p - start);
        if (n == 1 && (*start == 'x' || *start == 'X')) return s->x;
        if (n == 2 && !memcmp(start, "pi", n)) return 3.141592653589793;
        if (n == 1 && *start == 'e') return 2.718281828459045;
        graph_spaces(s);
        if (*s->p != '(') {
            s->ok = false;
            return 0;
        }
        ++s->p;
        double v = graph_sum(s, depth + 1);
        graph_spaces(s);
        if (*s->p != ')') {
            s->ok = false;
            return 0;
        }
        ++s->p;
        if (!s->ok || !isfinite(v)) {
            s->ok = false;
            return 0;
        }
        if (n == 3 && !memcmp(start, "sin", n)) v = sin(v);
        else if (n == 3 && !memcmp(start, "cos", n))
            v = cos(v);
        else if (n == 3 && !memcmp(start, "tan", n))
            v = tan(v);
        else if (n == 4 && !memcmp(start, "sqrt", n))
            v = sqrt(v);
        else if (n == 3 && !memcmp(start, "log", n))
            v = log(v);
        else if (n == 3 && !memcmp(start, "exp", n))
            v = exp(v);
        else if (n == 3 && !memcmp(start, "abs", n))
            v = fabs(v);
        else
            s->ok = false;
        if (!isfinite(v)) s->ok = false;
        return v;
    }
    s->ok = false;
    return 0;
}

static inline double graph_product(graph_parser_t *s, unsigned depth) {
    double v = graph_factor(s, depth);
    graph_spaces(s);
    while (s->ok && (*s->p == '*' || *s->p == '/')) {
        char op = *s->p++;
        double r = graph_factor(s, depth);
        if (op == '/' && r == 0) {
            s->ok = false;
            break;
        }
        v = op == '*' ? v * r : v / r;
        if (!isfinite(v)) s->ok = false;
        graph_spaces(s);
    }
    return v;
}

static inline double graph_sum(graph_parser_t *s, unsigned depth) {
    double v = graph_product(s, depth);
    graph_spaces(s);
    while (s->ok && (*s->p == '+' || *s->p == '-')) {
        char op = *s->p++;
        double r = graph_product(s, depth);
        v = op == '+' ? v + r : v - r;
        if (!isfinite(v)) s->ok = false;
        graph_spaces(s);
    }
    return v;
}

static inline bool graph_eval(const char *expression, double x, double *out) {
    if (!expression || !out || strlen(expression) > 96 || !isfinite(x)) return false;
    graph_parser_t s = {expression, x, true};
    double v = graph_sum(&s, 0);
    graph_spaces(&s);
    if (!s.ok || *s.p || !isfinite(v)) return false;
    *out = v;
    return true;
}

/* All plotted samples/ranges are finite and limited to 1e12 for safe mapping.
   These helpers never return an out-of-range pixel even on extreme inputs. */
static inline int graph_pixel(double value, double low, double high, int pixels) {
    if (!isfinite(value) || !isfinite(low) || !isfinite(high) || high <= low || low < -1e12 ||
        high > 1e12 || pixels < 2)
        return -1;
    if (value < low || value > high) return -1;
    double f = (value - low) / (high - low);
    return (int)(f * (pixels - 1) + 0.5);
}
