/*
 * test_expr.c — src/core/expr.c
 */

#include <stdbool.h>
#include <stddef.h>

#include "core/expr.h"
#include "core/graph_math.h"
#include "test_util.h"

static int lookup(void *ctx, const char *name, size_t len) {
    (void)ctx;
    if (len == 1 && name[0] == 'X') return 7;
    if (len == 1 && name[0] == 'Y') return 3;
    if (len == 3 && name[0] == 'a' && name[1] == 'n' && name[2] == 's') return 42;
    return 0;
}

static int eval(const char *expr, bool *ok) {
    return expr_eval(expr, lookup, NULL, ok);
}

static void test_graph_math(void) {
    double v = 0;
    CHECK(graph_eval("2.5 + x * 2", 4, &v));
    CHECK(fabs(v - 10.5) < 1e-9);
    CHECK(graph_eval("sin(pi / 2) + sqrt(9)", 0, &v));
    CHECK(fabs(v - 4) < 1e-9);
    CHECK(graph_eval("cos(0) + log(e) + abs(-2)", 0, &v));
    CHECK(fabs(v - 4) < 1e-9);
    CHECK(graph_eval("exp(0) + tan(0)", 0, &v));
    CHECK(fabs(v - 1) < 1e-9);
    CHECK(!graph_eval("1 / x", 0, &v));
    CHECK(!graph_eval("sqrt(-1)", 0, &v));
    CHECK(!graph_eval("exp(1000)", 0, &v));
    CHECK(!graph_eval("exp(-exp(1000))", 0, &v));
    CHECK(!graph_eval("foo(1)", 0, &v));
    CHECK(!graph_eval("x trailing", 0, &v));
    CHECK(!graph_eval("(1+2", 0, &v));
    CHECK(!graph_eval("((((((((((((((((((((1))))))))))))))))))))", 0, &v));
    CHECK_EQ(graph_pixel(0, -10, 10, 160), 80);
    CHECK_EQ(graph_pixel(-10, -10, 10, 160), 0);
    CHECK_EQ(graph_pixel(10, -10, 10, 160), 159);
    CHECK_EQ(graph_pixel(12, -10, 10, 160), -1);
    CHECK_EQ(graph_pixel(0, -1e12, 1e12, 160), 80);
    CHECK_EQ(graph_pixel(1, 1, 1, 160), -1);
}

void test_expr(void) {
    test_graph_math();
    bool ok = false;

    CHECK_EQ(eval("2+3*4", &ok), 14);
    CHECK(ok);
    CHECK_EQ(eval("(2+3)*4", &ok), 20);
    CHECK(ok);
    CHECK_EQ(eval("10/3", &ok), 3);
    CHECK(ok);
    CHECK_EQ(eval("10%3", &ok), 1);
    CHECK(ok);
    CHECK_EQ(eval("-5 + +3", &ok), -2);
    CHECK(ok);
    CHECK_EQ(eval(" 2 * ( 3 + 4 ) ", &ok), 14);
    CHECK(ok);

    /* Literals */
    CHECK_EQ(eval("0xFF", &ok), 255);
    CHECK(ok);
    CHECK_EQ(eval("0b1010", &ok), 10);
    CHECK(ok);
    CHECK_EQ(eval("0o17", &ok), 15);
    CHECK(ok);

    /* Variables */
    CHECK_EQ(eval("X*Y", &ok), 21);
    CHECK(ok);
    CHECK_EQ(eval("ans+1", &ok), 43);
    CHECK(ok);
    CHECK_EQ(eval("unknown", &ok), 0);
    CHECK(ok);

    /* Bitwise operators bind at multiplicative precedence. */
    CHECK_EQ(eval("6 & 3", &ok), 2);
    CHECK(ok);
    CHECK_EQ(eval("6 | 3", &ok), 7);
    CHECK(ok);
    CHECK_EQ(eval("6 ^ 3", &ok), 5);
    CHECK(ok);
    CHECK_EQ(eval("1 + 6 & 3", &ok), 3);
    CHECK(ok);

    /* Shifts and unary NOT */
    CHECK_EQ(eval("1 << 3", &ok), 8);
    CHECK(ok);
    CHECK_EQ(eval("16 >> 2", &ok), 4);
    CHECK(ok);
    CHECK_EQ(eval("1 + 2 << 2", &ok), 9);
    CHECK(ok);
    CHECK_EQ(eval("(179 >> 4) & 15", &ok), 11);
    CHECK(ok);
    CHECK_EQ(eval("~0", &ok), -1);
    CHECK(ok);
    CHECK_EQ(eval("~5 & 0xFF", &ok), 250);
    CHECK(ok);

    /* Comparisons */
    CHECK_EQ(eval("1==1", &ok), 1);
    CHECK(ok);
    CHECK_EQ(eval("1!=1", &ok), 0);
    CHECK(ok);
    CHECK_EQ(eval("2<=2", &ok), 1);
    CHECK(ok);
    CHECK_EQ(eval("2>=3", &ok), 0);
    CHECK(ok);
    CHECK_EQ(eval("1<2", &ok), 1);
    CHECK(ok);
    CHECK_EQ(eval("3>2", &ok), 1);
    CHECK(ok);
    CHECK_EQ(eval("4=4", &ok), 1);
    CHECK(ok);

    /* Error paths */
    CHECK_EQ(eval("1/0", &ok), 0);
    CHECK(!ok);
    CHECK_EQ(eval("1%0", &ok), 0);
    CHECK(!ok);
    CHECK_EQ(eval("2 3", &ok), 0);
    CHECK(!ok);
    CHECK_EQ(eval("(1+2", &ok), 0);
    CHECK(!ok);
    CHECK_EQ(eval("2+", &ok), 0);
    CHECK(!ok);
    CHECK_EQ(eval("", &ok), 0);
    CHECK(!ok);

    /* A NULL ok pointer is allowed. */
    CHECK_EQ(expr_eval("1+1", NULL, NULL, NULL), 2);
}
