#include "core/redir_capture.h"
#include "test_util.h"
void test_redir_capture(void) {
    redir_capture_t r = {0};
    char buf[3];
    redir_capture_char(&r, 'x');
    CHECK(!r.overflow);
    redir_capture_begin(&r, buf, sizeof buf);
    CHECK_STR_EQ(buf, "");
    redir_capture_char(&r, 'a');
    redir_capture_char(&r, 'b');
    CHECK_STR_EQ(buf, "ab");
    CHECK_EQ(r.pos, 2);
    CHECK(!r.overflow);
    redir_capture_char(&r, 'c');
    CHECK(r.overflow);
    CHECK_STR_EQ(buf, "ab");
    redir_capture_begin(&r, buf, 1);
    redir_capture_char(&r, 'x');
    CHECK(r.overflow);
    CHECK_STR_EQ(buf, "");
    redir_capture_begin(&r, 0, 0);
    redir_capture_char(&r, 'x');
    CHECK(r.overflow);
    redir_capture_begin(&r, buf, sizeof buf);
    CHECK(!r.overflow);
    CHECK_EQ(r.pos, 0);
}
