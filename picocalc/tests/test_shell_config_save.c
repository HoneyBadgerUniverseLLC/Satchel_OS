#include "core/shell_config_save.h"
#include "test_util.h"

void test_shell_config_save(void) {
    shell_vars_t table = {0};
    char buf[32];
    size_t len = 99;
    CHECK(shell_config_save(&table, buf, sizeof buf, &len));
    CHECK_EQ(len, 0);
    CHECK_STR_EQ(buf, "");
    CHECK(shell_vars_set(&table, "A", "one"));
    CHECK(shell_vars_set(&table, "B", ""));
    CHECK(shell_config_save(&table, buf, sizeof buf, &len));
    CHECK_STR_EQ(buf, "A=one\nB=\n");
    CHECK_EQ(len, 9);
    CHECK(shell_config_save(&table, buf, 10, &len));
    CHECK_EQ(len, 9);
    CHECK(!shell_config_save(&table, buf, 9, &len));
    CHECK_EQ(len, 0);
    CHECK(!shell_config_save(&table, buf, 0, &len));
    CHECK_EQ(len, 0);
    CHECK(!shell_config_save(NULL, buf, sizeof buf, &len));
    CHECK_EQ(len, 0);
    CHECK(!shell_config_save(&table, NULL, sizeof buf, &len));
    CHECK_EQ(len, 0);
    CHECK(!shell_config_save(&table, buf, sizeof buf, NULL));
    CHECK(shell_vars_unset(&table, "A"));
    CHECK(shell_vars_set(&table, "C", "new"));
    CHECK(shell_config_save(&table, buf, sizeof buf, &len));
    CHECK_STR_EQ(buf, "C=new\nB=\n");
}
