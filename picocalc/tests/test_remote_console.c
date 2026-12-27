#include "core/remote_console.h"
#include "test_util.h"

void test_remote_console(void) {
    rcon_operation_t op = RCON_STOP;
    const char *valid[] = {"HBRC/1 1 INFO\n", "HBRC/1 2 POWER\n", "HBRC/1 3 JOBS\n",
                           "HBRC/1 4 STOP\n"};
    const rcon_operation_t expected[] = {RCON_INFO, RCON_POWER, RCON_JOBS, RCON_STOP};
    for (unsigned i = 0; i < 4; ++i) {
        CHECK(rcon_parse(valid[i], strlen(valid[i]), i + 1u, &op));
        CHECK_EQ(op, expected[i]);
    }
    const char *bad[] = {"HBRC/1 0 INFO\n",
                         "HBRC/1 01 INFO\n",
                         "HBRC/1 +1 INFO\n",
                         "HBRC/1 1 INFO\r\n",
                         "HBRC/1 1 info\n",
                         "HBRC/1 1 INFO",
                         "HBRC/1 1  INFO\n",
                         "HBRC/1 1 INFO \n",
                         "HBRC/2 1 INFO\n",
                         "HBRC/1 1 RM\n",
                         "HBRC/1 1 INFO;RM\n",
                         "HBRC/1 1 INFO /\n",
                         "HBRC/1 1 INFO\nHBRC/1 2 STOP\n",
                         "HBRC/1 65 INFO\n",
                         "HBRC/1 9999999999999 INFO\n",
                         "HBRC/1 2 INFO\n",
                         ""};
    for (unsigned i = 0; i < sizeof bad / sizeof bad[0]; ++i) {
        op = RCON_STOP;
        CHECK(!rcon_parse(bad[i], strlen(bad[i]), 1u, &op));
        CHECK_EQ(op, RCON_STOP);
    }
    const char nul[] = "HBRC/1 1 IN\0O\n";
    CHECK(!rcon_parse(nul, sizeof nul - 1u, 1u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 0u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 65u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 2u, &op));
    CHECK(!rcon_parse(NULL, 0u, 1u, &op));
    CHECK(!rcon_parse(valid[0], strlen(valid[0]), 1u, NULL));
    CHECK(rcon_parse("HBRC/1 64 STOP\n", strlen("HBRC/1 64 STOP\n"), 64u, &op));
}
