#ifndef WIFI_SCAN_LIST_H
#define WIFI_SCAN_LIST_H
#include <string.h>
#include <stddef.h>
#define WIFI_SCAN_MAX 8
typedef struct {
    char ssid[33];
    int rssi, auth;
} wifi_scan_row;
typedef struct {
    wifi_scan_row rows[WIFI_SCAN_MAX];
    unsigned count;
} wifi_scan_list;
static inline void wifi_scan_add(wifi_scan_list *l, const char *ssid, int rssi, int auth) {
    if (!ssid || !*ssid || strlen(ssid) > 32) return;
    unsigned i = 0;
    for (; i < l->count; i++)
        if (l->rows[i].auth == auth && !strcmp(l->rows[i].ssid, ssid)) break;
    if (i < l->count) {
        if (rssi <= l->rows[i].rssi) return;
    } else if (l->count < WIFI_SCAN_MAX)
        l->count++;
    else {
        i = WIFI_SCAN_MAX - 1;
        if (rssi <= l->rows[i].rssi) return;
    }
    wifi_scan_row row = {.rssi = rssi, .auth = auth};
    memcpy(row.ssid, ssid, strlen(ssid) + 1);
    while (i && l->rows[i - 1].rssi < rssi) {
        l->rows[i] = l->rows[i - 1];
        i--;
    }
    l->rows[i] = row;
}
static inline void wifi_scan_display(char *out, const char *ssid) {
    size_t i = 0;
    for (; i < 32 && ssid[i]; i++) {
        unsigned char c = (unsigned char)ssid[i];
        out[i] = (c < 32 || c >= 127) ? '?' : (char)c;
    }
    out[i] = 0;
}
/* Positive index, -1 rescan, -2 manual, 0 cancel, -3 invalid. */
static inline int wifi_scan_choice(const char *s, unsigned count) {
    while (*s == ' ' || *s == '\t')
        s++;
    char c = *s;
    if (!c) return 0;
    s++;
    while (*s == ' ' || *s == '\t')
        s++;
    if (*s) return -3;
    if (c == '0' || c == 'q' || c == 'Q') return 0;
    if (c == 'r' || c == 'R') return -1;
    if (c == 'm' || c == 'M') return -2;
    if (c >= '1' && c <= '8' && (unsigned)(c - '0') <= count) return c - '0';
    return -3;
}
#endif
