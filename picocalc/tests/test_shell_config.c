#include "core/shell_config.h"
#include "test_util.h"

void test_shell_config(void) {
    char *name, *value;
    char line[80] = "  A = \"hello world\"  \r";
    CHECK(shell_config_parse(line, sizeof line, true, &name, &value));
    CHECK_STR_EQ(name, "A");
    CHECK_STR_EQ(value, "hello world");
    strcpy(line, "A=''");
    CHECK(shell_config_parse(line, sizeof line, false, &name, &value));
    CHECK_STR_EQ(value, "");
    strcpy(line, "A=");
    CHECK(!shell_config_parse(line, sizeof line, false, &name, &value));
    CHECK(name == NULL && value == NULL);
    strcpy(line, "A=");
    CHECK(shell_config_parse(line, sizeof line, true, &name, &value));
    CHECK_STR_EQ(value, "");
    strcpy(line, "A=\"x\" suffix");
    CHECK(shell_config_parse(line, sizeof line, true, &name, &value));
    CHECK_STR_EQ(value, "\"x\" suffix");
    strcpy(line, "A=x=y");
    CHECK(shell_config_parse(line, sizeof line, true, &name, &value));
    CHECK_STR_EQ(value, "x=y");
    strcpy(line, "=bad");
    CHECK(!shell_config_parse(line, sizeof line, true, &name, &value));
    strcpy(line, "  # comment");
    CHECK(!shell_config_parse(line, sizeof line, true, &name, &value));
    strcpy(line, "noequals");
    CHECK(!shell_config_parse(line, sizeof line, true, &name, &value));
    char bad[3] = {'A', '=', 'x'};
    CHECK(!shell_config_parse(bad, sizeof bad, true, &name, &value));
    CHECK(!shell_config_parse(NULL, 0, true, &name, &value));
    CHECK(!shell_config_parse(line, sizeof line, true, NULL, &value));
    CHECK(!shell_config_parse(line, sizeof line, true, &name, &name));
}
