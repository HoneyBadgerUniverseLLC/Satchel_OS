#include "core/text_buffer.h"
#include "core/editor_syntax.h"
#include "test_util.h"

static void test_syntax(void) {
    uint8_t roles[40];
    bool block = false;
    CHECK_EQ(syntax_language("/src/HELLO.BAS"), SYN_BASIC);
    CHECK_EQ(syntax_language("main.tc"), SYN_C);
    CHECK_EQ(syntax_language("stack.FORTH"), SYN_FORTH);
    CHECK_EQ(syntax_language("test.PILOT"), SYN_PILOT);
    CHECK_EQ(syntax_language("note.txt"), SYN_PLAIN);
    const char *basic = "10 PrInT \"REM\" : REM note";
    syntax_line(SYN_BASIC, basic, strlen(basic), 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[0], SYN_NUMBER);
    CHECK_EQ(roles[3], SYN_KEY);
    CHECK_EQ(roles[9], SYN_STRING);
    CHECK_EQ(roles[17], SYN_COMMENT);
    CHECK_EQ(roles[23], SYN_COMMENT);
    syntax_line(SYN_BASIC, basic, strlen(basic), 11, roles, 3, &block);
    CHECK_EQ(roles[0], SYN_STRING);
    CHECK_EQ(roles[2], SYN_STRING);
    const char *c = "int print2 = 32; /* comment";
    syntax_line(SYN_C, c, strlen(c), 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[0], SYN_KEY);
    CHECK_EQ(roles[4], SYN_TEXT);
    CHECK_EQ(roles[13], SYN_NUMBER);
    CHECK_EQ(roles[17], SYN_COMMENT);
    CHECK(block);
    const char *next = "still */ return 1; // tail";
    syntax_line(SYN_C, next, strlen(next), 0, roles, sizeof roles, &block);
    CHECK(!block);
    CHECK_EQ(roles[0], SYN_COMMENT);
    CHECK_EQ(roles[9], SYN_KEY);
    CHECK_EQ(roles[19], SYN_COMMENT);
    const char *quoted = "\"/* no */\" int";
    syntax_line(SYN_C, quoted, strlen(quoted), 0, roles, sizeof roles, &block);
    CHECK(!block);
    CHECK_EQ(roles[1], SYN_STRING);
    CHECK_EQ(roles[11], SYN_KEY);
    syntax_line(SYN_C, "/*", 2, 0, NULL, 0, &block);
    CHECK(block);
    syntax_line(SYN_C, "/*", 0, 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[0], SYN_TEXT);
    syntax_line(SYN_C, "x */", 4, 100, roles, sizeof roles, &block);
    CHECK(!block);
    CHECK_EQ(roles[0], SYN_TEXT);
    const char *forth = "DUP 2 ( note ) .\" hi\"";
    syntax_line(SYN_FORTH, forth, strlen(forth), 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[0], SYN_KEY);
    CHECK_EQ(roles[4], SYN_NUMBER);
    CHECK_EQ(roles[7], SYN_COMMENT);
    CHECK_EQ(roles[15], SYN_STRING);
    const char *pilot = "%A:Y:T:Hello";
    syntax_line(SYN_PILOT, pilot, strlen(pilot), 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[0], SYN_KEY);
    CHECK_EQ(roles[6], SYN_KEY);
    CHECK_EQ(roles[7], SYN_TEXT);
    syntax_line(SYN_PILOT, "T:A: prompt", 11, 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[0], SYN_KEY);
    CHECK_EQ(roles[2], SYN_TEXT);
    syntax_line(SYN_PLAIN, basic, strlen(basic), 0, roles, sizeof roles, &block);
    CHECK_EQ(roles[3], SYN_TEXT);
    const char tiny[] = {'i', 'f'};
    syntax_line(SYN_C, tiny, sizeof tiny, 1, roles, 1, &block);
    CHECK_EQ(roles[0], SYN_KEY);
}

void test_text_buffer(void) {
    test_syntax();
    char a[9] = "abc\nd\n", undo[9];
    text_buffer_t b = {.data = a, .other = undo, .cap = 8, .len = 6, .pos = 3};
    text_vertical(&b, 1);
    CHECK_EQ(b.pos, 5);
    text_vertical(&b, 1);
    CHECK_EQ(b.pos, 6);
    text_vertical(&b, -1);
    CHECK_EQ(b.pos, 4);
    CHECK(text_change(&b, 4, 0, "xy", 2));
    CHECK_STR_EQ(b.data, "abc\nxyd\n");
    CHECK(!text_change(&b, 6, 0, "!", 1));
    CHECK(!text_change(&b, 8, 1, NULL, 0));
    CHECK(b.dirty);
    text_reverse(&b);
    CHECK(!b.dirty);
    CHECK_EQ(b.pos, 4);
    CHECK_STR_EQ(b.data, "abc\nd\n");
    text_reverse(&b);
    CHECK_EQ(b.len, 8);
    CHECK(text_find(&b, "abc"));
    CHECK_EQ(b.pos, 0);
    CHECK(!text_find(&b, "missing"));
    CHECK(text_change(&b, 3, 1, NULL, 0));
    CHECK_STR_EQ(b.data, "abcxyd\n");
    CHECK(text_change(&b, 0, 7, NULL, 0));
    CHECK_EQ(b.len, 0);
    CHECK(!text_find(&b, "abc"));
}
