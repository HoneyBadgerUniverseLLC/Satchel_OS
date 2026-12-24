#include "datetime.h"

int64_t datetime_ymd_to_epoch_ms(int y, int m, int d, int hh, int mm, int ss) {
    y -= (m <= 2);
    int era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153U * (unsigned)(m + (m > 2 ? -3 : 9)) + 2U) / 5U + (unsigned)(d - 1);
    unsigned doe = yoe * 365U + yoe / 4U - yoe / 100U + doy;
    int64_t days = (int64_t)era * 146097LL + (int64_t)doe - 719468LL;
    return (days * 86400LL + (int64_t)hh * 3600LL + (int64_t)mm * 60LL + (int64_t)ss) * 1000LL;
}

void datetime_epoch_ms_to_ymd(int64_t ms, int *y, int *mo, int *d, int *hh, int *mm, int *ss) {
    int64_t s = ms / 1000;
    int64_t day = s / 86400;
    if (s < 0 && (s % 86400)) day--;
    int64_t tod = s - day * 86400;
    *hh = (int)(tod / 3600);
    *mm = (int)((tod / 60) % 60);
    *ss = (int)(tod % 60);
    int64_t z = day + 719468;
    int64_t era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    int yr = (int)yoe + (int)era * 400;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    unsigned dd = doy - (153 * mp + 2) / 5 + 1;
    unsigned mn = mp + (mp < 10 ? 3 : -9);
    yr += (mn <= 2);
    *y = yr;
    *mo = (int)mn;
    *d = (int)dd;
}

#include <string.h>

const char *const datetime_zones[DATETIME_ZONE_COUNT] = {"UTC",
                                                         "America/New_York",
                                                         "America/Chicago",
                                                         "America/Denver",
                                                         "America/Los_Angeles",
                                                         "America/Phoenix",
                                                         "America/Anchorage",
                                                         "Pacific/Honolulu",
                                                         "Europe/London",
                                                         "Europe/Berlin",
                                                         "Asia/Kolkata",
                                                         "Asia/Tokyo",
                                                         "Pacific/Auckland"};
int datetime_zone_find(const char *name) {
    for (int i = 0; i < DATETIME_ZONE_COUNT; ++i)
        if (!strcmp(name, datetime_zones[i])) return i;
    return -1;
}
static int sunday(int y, int m, int first) {
    int weekday = (int)((datetime_ymd_to_epoch_ms(y, m, first, 0, 0, 0) / 86400000 + 4) % 7);
    if (weekday < 0) weekday += 7;
    return first + (7 - weekday) % 7;
}
int datetime_zone_offset(unsigned zone, int64_t utc) {
    static const short offsets[] = {0,    -300, -360, -420, -480, -420, -540,
                                    -600, 0,    60,   330,  540,  720};
    if (zone >= DATETIME_ZONE_COUNT) return 0;
    int off = offsets[zone];
    if (zone == 0 || zone == 5 || zone == 7 || zone == 10 || zone == 11) return off;
    int y, m, d, h, mi, s;
    datetime_epoch_ms_to_ymd(utc, &y, &m, &d, &h, &mi, &s);
    int64_t start, end;
    if (zone <= 6) {
        if (y < 2007) return off;
        start = datetime_ymd_to_epoch_ms(y, 3, sunday(y, 3, 8), 2, 0, 0) - (int64_t)off * 60000;
        end = datetime_ymd_to_epoch_ms(y, 11, sunday(y, 11, 1), 2, 0, 0) -
              (int64_t)(off + 60) * 60000;
    } else if (zone == 12) {
        if (y < 2007) return off;
        start = datetime_ymd_to_epoch_ms(y, 9, sunday(y, 9, 24), 2, 0, 0) - (int64_t)off * 60000;
        end =
            datetime_ymd_to_epoch_ms(y, 4, sunday(y, 4, 1), 3, 0, 0) - (int64_t)(off + 60) * 60000;
        return off + ((utc >= start || utc < end) ? 60 : 0);
    } else {
        if (y < 1996) return off;
        start = datetime_ymd_to_epoch_ms(y, 3, sunday(y, 3, 25), 1, 0, 0);
        end = datetime_ymd_to_epoch_ms(y, 10, sunday(y, 10, 25), 1, 0, 0);
    }
    return off + ((utc >= start && utc < end) ? 60 : 0);
}
