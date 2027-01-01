#include "core/shell_vars.h"
#include "test_util.h"

void test_shell_vars(void) {
    shell_vars_t vars = {0}, other = {0};
    CHECK(shell_vars_lookup(&vars, "A") == NULL);
    CHECK(!shell_vars_unset(&vars, "A"));
    CHECK(shell_vars_set(&vars, "A", "one"));
    CHECK_STR_EQ(shell_vars_lookup(&vars, "A"), "one");
    CHECK(shell_vars_set(&vars, "A", "two"));
    CHECK_STR_EQ(shell_vars_lookup(&vars, "A"), "two");
    CHECK(shell_vars_set(&other, "A", "other"));
    CHECK_STR_EQ(shell_vars_lookup(&other, "A"), "other");
    CHECK(shell_vars_unset(&vars, "A"));
    CHECK(shell_vars_lookup(&vars, "A") == NULL);
    CHECK_STR_EQ(shell_vars_lookup(&other, "A"), "other");
    CHECK(!shell_vars_unset(&vars, "A"));
    CHECK(shell_vars_set(&vars, "EMPTY", NULL));
    CHECK_STR_EQ(shell_vars_lookup(&vars, "EMPTY"), "");
    CHECK(!shell_vars_set(NULL, "A", "x"));
    CHECK(!shell_vars_set(&vars, NULL, "x"));
    CHECK(!shell_vars_set(&vars, "", "x"));
    CHECK(shell_vars_lookup(NULL, "A") == NULL);
    CHECK(shell_vars_lookup(&vars, NULL) == NULL);
    CHECK(shell_vars_lookup(&vars, "") == NULL);
    CHECK(!shell_vars_unset(NULL, "A"));
    CHECK(!shell_vars_unset(&vars, NULL));
    CHECK(!shell_vars_unset(&vars, ""));
    CHECK(shell_vars_at(NULL, 0) == NULL);
    CHECK(shell_vars_at(&vars, SHELL_VARS_MAX) == NULL);
    CHECK(shell_vars_unset(&vars, "EMPTY"));

    for (size_t i = 0; i < SHELL_VARS_MAX; ++i) {
        char name[16];
        snprintf(name, sizeof name, "VAR%u", (unsigned)i);
        CHECK(shell_vars_set(&vars, name, "value"));
        CHECK_STR_EQ(shell_vars_lookup(&vars, name), "value");
    }
    CHECK(!shell_vars_set(&vars, "EXTRA", "x"));
    CHECK(shell_vars_set(&vars, "VAR5", "changed"));
    CHECK_STR_EQ(shell_vars_lookup(&vars, "VAR5"), "changed");
    CHECK(shell_vars_unset(&vars, "VAR2"));
    CHECK(shell_vars_at(&vars, 2) == NULL);
    CHECK(shell_vars_set(&vars, "VAR5", "still same slot"));
    CHECK(shell_vars_at(&vars, 2) == NULL);
    CHECK(shell_vars_set(&vars, "NEW", "reused"));
    const shell_var_entry_t *entry = shell_vars_at(&vars, 2);
    CHECK(entry != NULL);
    if (entry) CHECK_STR_EQ(entry->name, "NEW");
    CHECK_STR_EQ(shell_vars_lookup(&vars, "NEW"), "reused");

    char long_name[30], short_name[16], long_value[300], short_value[256];
    memset(long_name, 'n', sizeof long_name - 1);
    long_name[sizeof long_name - 1] = 0;
    memset(short_name, 'n', sizeof short_name - 1);
    short_name[sizeof short_name - 1] = 0;
    memset(long_value, 'v', sizeof long_value - 1);
    long_value[sizeof long_value - 1] = 0;
    memset(short_value, 'v', sizeof short_value - 1);
    short_value[sizeof short_value - 1] = 0;
    CHECK(shell_vars_set(&other, long_name, long_value));
    CHECK(shell_vars_lookup(&other, long_name) == NULL);
    CHECK_STR_EQ(shell_vars_lookup(&other, short_name), short_value);
    CHECK(shell_vars_set(&other, short_name, "updated"));
    CHECK_STR_EQ(shell_vars_lookup(&other, short_name), "updated");
}
