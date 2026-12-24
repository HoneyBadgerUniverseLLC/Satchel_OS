// SPDX-License-Identifier: GPL-3.0-only
#include "test_util.h"
#include "ui/ui.h"
#include "lcd.h"

/* sRGB relative luminance, scaled by 1e6, after RGB565 quantisation. */
static const uint32_t srgb5[32] = {0,      2428,   5182,   9721,   15209,  22174,  30713,  42311,
                                   54480,  68478,  84376,  102242, 124772, 147027, 171441, 198069,
                                   230740, 262251, 296138, 332452, 376262, 417885, 462077, 508881,
                                   558340, 617207, 672443, 730461, 791298, 863157, 930111, 1000000};
static const uint32_t srgb6[64] = {
    0,      1214,   2428,   3677,   5182,   6995,   9134,   11612,  14444,  17642,  21219,
    26241,  30713,  35601,  40915,  46665,  52861,  59511,  66626,  74214,  82283,  90842,
    99899,  109462, 119538, 130136, 141263, 152926, 165132, 177888, 191202, 205079, 223228,
    238398, 254152, 270498, 287441, 304987, 323143, 341914, 361307, 381326, 401978, 423268,
    445201, 467784, 491021, 514918, 539479, 564712, 590619, 617207, 644480, 679542, 708376,
    737910, 768151, 799103, 830770, 863157, 896269, 930111, 964686, 1000000};
static uint32_t luminance(uint32_t color) {
    return (uint32_t)(((uint64_t)2126 * srgb5[(color >> 19) & 31u] +
                       (uint64_t)7152 * srgb6[(color >> 10) & 63u] +
                       (uint64_t)722 * srgb5[(color >> 3) & 31u]) /
                      10000u);
}
static bool readable(uint32_t a, uint32_t b) {
    uint32_t l1 = luminance(a), l2 = luminance(b);
    uint32_t hi = l1 > l2 ? l1 : l2, lo = l1 > l2 ? l2 : l1;
    return 2 * (hi + 50000) >= 9 * (lo + 50000);
}
void test_ui_themes(void) {
    static const char *names[] = {
        "noir", "paper",         "green", "amber", "cyan", "blue",     "matrix",   "white",
        "dark", "high-contrast", "linen", "sky",   "sage", "lavender", "graphite", "deep-ocean"};
    ui_theme_clear_user();
    ui_theme_defer_paint(true);
    const int count = ui_theme_count();
    CHECK_EQ(count, sizeof names / sizeof names[0]);
    for (int i = 0; i < count && i < (int)(sizeof names / sizeof names[0]); ++i) {
        CHECK_STR_EQ(ui_theme_name(i), names[i]);
        CHECK(ui_theme_set(names[i]));
        CHECK_EQ(ui_theme_current(), i);
        uint32_t colors[UI_ROLE_COUNT] = {0};
        for (int role = 0; role < UI_ROLE_COUNT; ++role) {
            CHECK(ui_theme_color(i, role, &colors[role]));
            CHECK_EQ(ui_color((ui_role_t)role), colors[role]);
        }
        for (int role = UI_TEXT; role <= UI_ERROR; ++role) {
            CHECK(readable(colors[role], colors[UI_BG]));
            if (role != UI_TEXT) CHECK(readable(colors[role], colors[UI_PANEL]));
        }
        CHECK(readable(colors[UI_PANEL_TEXT], colors[UI_PANEL]));
        CHECK(readable(colors[UI_SELECT_TEXT], colors[UI_SELECT_BG]));
        CHECK(readable(colors[UI_STATUS_TEXT], colors[UI_STATUS_BG]));
    }
    CHECK(!ui_theme_set_index(-1));
    CHECK(!ui_theme_set_index(count));
    CHECK(!ui_theme_set("not-a-theme"));
    CHECK_EQ(ui_color((ui_role_t)-1), LCD_WHITE);
    uint32_t sample[UI_ROLE_COUNT] = {0};
    CHECK_EQ(ui_theme_register("amber", sample), -1);
    CHECK_EQ(ui_theme_register("choose", sample), -1);
    CHECK_EQ(ui_theme_register("default", sample), -1);
    CHECK_EQ(ui_theme_register("123456789012345678901234", sample), -1);
    CHECK_EQ(ui_theme_register("custom", sample), count);
    CHECK_EQ(ui_theme_register("custom", sample), count);
    CHECK_EQ(ui_theme_count(), count + 1);
    CHECK(ui_theme_set("custom"));
    CHECK_STR_EQ(ui_theme_current_name(), "custom");
    ui_theme_clear_user();
    CHECK_EQ(ui_theme_count(), count);
    CHECK_STR_EQ(ui_theme_current_name(), "noir");
    ui_theme_defer_paint(false);
}
