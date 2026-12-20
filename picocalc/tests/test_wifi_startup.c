#include "core/wifi_startup.h"
#include "test_sd.h"
#include "test_util.h"
void test_wifi_startup(void) {
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK(!wifi_startup_enabled());
    CHECK(wifi_startup_set(true));
    CHECK(wifi_startup_enabled());
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK(wifi_startup_enabled());
    CHECK(wifi_startup_set(false));
    CHECK_EQ(fat_mount(), FAT_OK);
    CHECK(!wifi_startup_enabled());
    CHECK_EQ(fat_write_atomic(WIFI_STARTUP_PATH, (const uint8_t *)"on", 2), FAT_OK);
    CHECK(!wifi_startup_enabled());
    CHECK_EQ(fat_write_atomic(WIFI_STARTUP_PATH, (const uint8_t *)"on\nX", 4), FAT_OK);
    CHECK(!wifi_startup_enabled());
    CHECK_EQ(fat_write_atomic(WIFI_STARTUP_PATH, (const uint8_t *)"ON\n", 3), FAT_OK);
    CHECK(!wifi_startup_enabled());
    CHECK_EQ(fat_unlink(WIFI_STARTUP_PATH), FAT_OK);
    CHECK(!wifi_startup_enabled());
}
