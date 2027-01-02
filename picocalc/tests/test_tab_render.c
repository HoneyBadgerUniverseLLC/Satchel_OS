#include "core/tab_render.h"
#include "test_util.h"
void test_tab_render(void) {
    char buf[32];
    CHECK_EQ(tab_render(buf, sizeof buf, "run /", "FOO", false), 9);
    CHECK_STR_EQ(buf, "run /foo ");
    CHECK_EQ(tab_render(buf, sizeof buf, "cd ", "DOCS", true), 8);
    CHECK_STR_EQ(buf, "cd docs/");
    CHECK_EQ(tab_render(buf, 5, "ab", "CDEF", false), 4);
    CHECK_STR_EQ(buf, "abc ");
    CHECK_EQ(tab_render(buf, 1, "A", "B", true), 0);
    CHECK_STR_EQ(buf, "");
    CHECK_EQ(tab_render(0, 0, "A", "B", false), 0);
}
