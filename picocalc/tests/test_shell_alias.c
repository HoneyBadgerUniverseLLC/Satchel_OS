#include "core/shell_alias.h"
#include "test_util.h"

void test_shell_alias(void) {
    shell_vars_t aliases = {0};
    char line[256] = "missing";
    CHECK(!shell_alias_expand_once(&aliases, line, sizeof line));
    CHECK_STR_EQ(line, "missing");
    CHECK(shell_vars_set(&aliases, "ll", "ls -l"));
    strcpy(line, " \tll  folder");
    CHECK(shell_alias_expand_once(&aliases, line, sizeof line));
    CHECK_STR_EQ(line, "ls -l folder");
    char small[4] = "ll";
    CHECK(shell_alias_expand_once(&aliases, small, sizeof small));
    CHECK_STR_EQ(small, "ls ");
    char unterminated[2] = {'l', 'l'};
    CHECK(!shell_alias_expand_once(&aliases, unterminated, sizeof unterminated));
    CHECK(!shell_alias_expand_once(NULL, line, sizeof line));
    CHECK(!shell_alias_expand_once(&aliases, NULL, sizeof line));
    CHECK(!shell_alias_expand_once(&aliases, line, 0));
    CHECK(shell_vars_set(&aliases, "self", "self"));
    strcpy(line, "self");
    CHECK(!shell_alias_expand_once(&aliases, line, sizeof line));
    CHECK(shell_vars_set(&aliases, "a", "b"));
    CHECK(shell_vars_set(&aliases, "b", "echo ok"));
    strcpy(line, "a");
    CHECK(shell_alias_expand_once(&aliases, line, sizeof line));
    CHECK_STR_EQ(line, "b");
    shell_alias_expand(&aliases, line, sizeof line);
    CHECK_STR_EQ(line, "echo ok");
    CHECK(shell_vars_set(&aliases, "loop", "loop x"));
    strcpy(line, "loop");
    shell_alias_expand(&aliases, line, sizeof line);
    CHECK_STR_EQ(line, "loop x x x x x x x x");
}
