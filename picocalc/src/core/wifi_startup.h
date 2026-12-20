#ifndef WIFI_STARTUP_H
#define WIFI_STARTUP_H
#include <stdbool.h>
#include <string.h>
#include "fat.h"
#define WIFI_STARTUP_PATH "/WIFIAUTO.CFG"
/* Missing, malformed or inaccessible settings always fail closed. */
static inline bool wifi_startup_enabled(void) {
    fat_file_t file;
    char value[3];
    return fat_open(WIFI_STARTUP_PATH, &file) == FAT_OK && file.size == sizeof value &&
           fat_read(&file, value, sizeof value) == (int32_t)sizeof value &&
           memcmp(value, "on\n", sizeof value) == 0;
}
static inline bool wifi_startup_set(bool on) {
    const char *value = on ? "on\n" : "off\n";
    return fat_write_atomic(WIFI_STARTUP_PATH, (const uint8_t *)value, (uint32_t)strlen(value)) ==
           FAT_OK;
}
#endif
