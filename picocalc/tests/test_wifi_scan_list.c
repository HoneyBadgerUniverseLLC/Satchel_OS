#include "core/wifi_scan_list.h"
#include "test_util.h"
void test_wifi_scan_list(void) {
    wifi_scan_list list = {0};
    wifi_scan_add(&list, "", -1, 0);
    CHECK_EQ(list.count, 0);
    wifi_scan_add(&list, "A", -80, 3);
    wifi_scan_add(&list, "B", -50, 0);
    wifi_scan_add(&list, "A", -90, 3);
    CHECK_EQ(list.count, 2);
    CHECK_STR_EQ(list.rows[0].ssid, "B");
    wifi_scan_add(&list, "A", -40, 3);
    CHECK_STR_EQ(list.rows[0].ssid, "A");
    CHECK_EQ(list.rows[0].rssi, -40);
    wifi_scan_add(&list, "A", -60, 0);
    CHECK_EQ(list.count, 3);
    for (int i = 0; i < 20; i++) {
        char name[8];
        snprintf(name, sizeof name, "N%d", i);
        wifi_scan_add(&list, name, -100 + i, 3);
    }
    CHECK_EQ(list.count, 8);
    for (unsigned i = 1; i < list.count; i++)
        CHECK(list.rows[i - 1].rssi >= list.rows[i].rssi);
    wifi_scan_add(&list, "new", -1, 3);
    CHECK_STR_EQ(list.rows[0].ssid, "new");
    CHECK_EQ(list.count, 8);
    wifi_scan_add(&list, "abcdefghijklmnopqrstuvwxyz123456", -2, 3);
    CHECK_EQ(strlen(list.rows[1].ssid), 32);
    wifi_scan_add(&list, "abcdefghijklmnopqrstuvwxyz1234567", 0, 3);
    CHECK_STR_EQ(list.rows[0].ssid, "new");
    char buf[33];
    wifi_scan_display(buf, "ab\x1b"
                           "cd");
    CHECK_STR_EQ(buf, "ab?cd");
    CHECK_EQ(wifi_scan_choice(" 1 ", 8), 1);
    CHECK_EQ(wifi_scan_choice("8", 8), 8);
    CHECK_EQ(wifi_scan_choice("4", 3), -3);
    CHECK_EQ(wifi_scan_choice("11", 8), -3);
    CHECK_EQ(wifi_scan_choice("r", 8), -1);
    CHECK_EQ(wifi_scan_choice("M", 0), -2);
    CHECK_EQ(wifi_scan_choice("0", 8), 0);
    CHECK_EQ(wifi_scan_choice("", 0), 0);
    CHECK_EQ(wifi_scan_choice("q", 8), 0);
}
