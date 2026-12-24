/* Independent host simulator keyboard contract probe; not a firmware app. */
#include "mapp.h"
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define REQUIRE(test) do { if (!(test)) { \
    fprintf(stderr, "assertion failed: %s (line %d)\n", #test, __LINE__); \
    return 1; \
} } while (0)

int32_t mapp_main(const mapp_api_t *api, int32_t argc, char **argv) {
    const uint32_t start = api->timer_millis();
    puts("APP_STARTED");
    fflush(stdout);
    REQUIRE(argc == 2);
    if (strcmp(argv[1], "default") == 0) {
        REQUIRE(api->keyboard_try_read() == -1);
        REQUIRE(api->keyboard_read() == 'q');
        REQUIRE(api->timer_millis() - start >= 500u);
        REQUIRE(api->keyboard_try_read() == 'q');
    } else if (strcmp(argv[1], "mixed") == 0) {
        REQUIRE(api->keyboard_try_read() == -1);
        REQUIRE(api->keyboard_read() == 65);
        REQUIRE(api->timer_millis() - start >= 100u);
        REQUIRE(api->keyboard_try_read() == 66);
        REQUIRE(api->keyboard_try_read() == -1);
        REQUIRE(api->keyboard_read() == 0);
        /* A later scheduled key must not be overtaken by the default q. */
        REQUIRE(api->keyboard_read() == INT32_MAX);
        REQUIRE(api->timer_millis() - start >= 800u);
        REQUIRE(api->keyboard_read() == 'q');
        REQUIRE(api->keyboard_try_read() == 'q');
    } else if (strcmp(argv[1], "max") == 0) {
        for (int32_t i = 0; i < 64; ++i)
            REQUIRE(api->keyboard_try_read() == i);
        REQUIRE(api->keyboard_try_read() == -1);
        REQUIRE(api->keyboard_read() == 'q');
    } else if (strcmp(argv[1], "early") == 0) {
        REQUIRE(api->keyboard_try_read() == 113);
        /* An explicit quit must not have to wait for future events. */
    } else {
        REQUIRE(0);
    }
    puts("PASS_KEYS");
    return 0;
}
