#pragma once

#include <stdint.h>

int64_t datetime_ymd_to_epoch_ms(int year, int month, int day, int hour, int minute, int second);
void datetime_epoch_ms_to_ymd(int64_t epoch_ms, int *year, int *month, int *day, int *hour,
                              int *minute, int *second);

#define DATETIME_ZONE_COUNT 13
extern const char *const datetime_zones[DATETIME_ZONE_COUNT];
int datetime_zone_find(const char *name);
int datetime_zone_offset(unsigned zone, int64_t utc_ms);
