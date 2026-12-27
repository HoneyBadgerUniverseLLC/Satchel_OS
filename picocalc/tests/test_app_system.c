/*
 * test_app_system.c — dashboard, clock and timer screens on the virtual LCD.
 */
#include "apps/app_internal.h"
#include "fat.h"
#include "core/datetime.h"
#include "core/jobs.h"
#include "apps.h"
#include "lcd.h"
#include "kbd.h"
#include "mock_apps.h"
#include "mock_lcd.h"
#include "test_sd.h"
#include "syscall.h"
#include "test_util.h"
#include "ui/ui.h"

#include <string.h>

static void reset_app(void) {
    test_sd_format();
    CHECK_EQ(fat_mount(), FAT_OK);
    mock_apps_reset();
    mock_lcd_reset();
    mock_lcd_capture_on_clear(true);
}

void test_app_system(void) {
    reset_app();
    mock_apps_push_key('b');
    mock_apps_push_key('\t');
    mock_apps_push_key('\r');
    mock_apps_push_key(27);
    app_dashboard("burrows");
    CHECK_STR_EQ(mock_apps_last_command(), "browse");
    CHECK(strstr(mock_lcd_captured_row(0), "Burrows Micro") != NULL);
    CHECK(strstr(mock_lcd_captured_row(1), "82%") != NULL);
    CHECK(strstr(mock_lcd_captured_row(4), ">[B]") != NULL);
    /* The Burrows Activity shortcut enters the manager without launching an app.
       Pausing and cancelling use the same queue as shell controls. */
    reset_app();
    task_queue_t *queue = task_system_queue();
    *queue = (task_queue_t){0};
    ui_notify(NULL);
    uint32_t due = task_reminder(queue, UINT32_MAX - 999u, 1, 1, "QA due");
    mock_apps_push_key(-1);
    mock_apps_push_key(27);
    app_dashboard("burrows");
    CHECK_EQ(task_find(queue, due)->state, TASK_DONE);
    CHECK_STR_EQ(ui_notice(), "QA due");
    CHECK_EQ(task_clear_finished(queue), 1);
    ui_notify(NULL);
    uint32_t id = task_reminder(queue, 0, 60, 2, "QA reminder");
    mock_apps_push_key('a');
    mock_apps_push_key('p');
    mock_apps_push_key(27);
    mock_apps_push_key(27);
    app_dashboard("burrows");
    CHECK_EQ(task_find(queue, id)->state, TASK_PAUSED);
    CHECK_EQ(mock_apps_pending_keys(), 0);
    mock_apps_push_key('p');
    mock_apps_push_key('c');
    mock_apps_push_key(27);
    app_task_manager();
    CHECK_EQ(task_find(queue, id)->state, TASK_CANCELLED);
    CHECK(strstr(mock_lcd_captured_row(0), "Task Scheduler") != NULL);
    mock_apps_push_key('x');
    mock_apps_push_key(27);
    app_task_manager();
    CHECK(task_find(queue, id) == NULL);
    CHECK_EQ(mock_apps_pending_keys(), 0);

    /* Idle dimming is cooperative; waking by selecting a task and leaving
       the manager restores the user brightness without consuming that key. */
    reset_app();
    app_power_set_profile(POWER_SAVE);
    mock_apps_idle_step(15000);
    kbd_set_backlight(170);
    app_power_display_stats_t before = app_power_display_stats();
    mock_apps_push_key(-1);
    mock_apps_push_key(-1);
    mock_apps_push_key('a');
    mock_apps_push_key(-1);
    mock_apps_push_key(27);
    mock_apps_push_key(27);
    app_dashboard("burrows");
    app_power_display_stats_t after = app_power_display_stats();
    CHECK_EQ(after.dim_requests - before.dim_requests, 2);
    CHECK_EQ(after.dim_applied - before.dim_applied, 2);
    CHECK_EQ(after.restore_requests - before.restore_requests, 2);
    CHECK_EQ(after.restore_applied - before.restore_applied, 2);
    CHECK_EQ(kbd_backlight(), 170);
    CHECK_EQ(mock_apps_pending_keys(), 0);
    reset_app();
    app_power_set_profile(POWER_OFF);
    mock_apps_idle_step(120000);
    mock_apps_push_key(-1);
    mock_apps_push_key(27);
    app_task_manager();
    CHECK_EQ(app_power_display_stats().dim_requests, after.dim_requests);
    CHECK_EQ(kbd_backlight(), 255);
    app_power_set_profile(POWER_NORMAL);
    mock_apps_reset();

    /* Status is below the header; a letter shortcut dispatches its app. */
    reset_app();
    mock_apps_push_key('b');
    mock_apps_push_key(0x1B);
    app_dashboard(NULL);
    CHECK_STR_EQ(mock_apps_last_command(), "browse");
    CHECK(strstr(mock_lcd_captured_row(1), "82%") != NULL);
    CHECK(strstr(mock_lcd_captured_row(1), "00:00:00") != NULL);

    CHECK(strstr(mock_lcd_captured_row(0), "Dashboard") != NULL);
    CHECK(strstr(mock_lcd_captured_row(4), "[B] Browse files") != NULL);
    CHECK(strstr(mock_lcd_captured_row(4), "[G] Games") != NULL);
    CHECK(strstr(mock_lcd_captured_row(16), "[H] Home launcher") != NULL);

    reset_app();
    mock_apps_push_key(0xB7);
    mock_apps_push_key(0xB4);
    mock_apps_push_key('\r');
    mock_apps_push_key(0x1B);
    app_dashboard(NULL);
    CHECK_STR_EQ(mock_apps_last_command(), "sprite");
    CHECK(strstr(mock_lcd_captured_row(6), ">[Y] Sprite editor") != NULL);

    /* Games owns the screen until Esc, then the dashboard restores both columns. */
    reset_app();
    mock_apps_push_key('g');
    mock_apps_push_key(0xB4);
    mock_apps_push_key('\r');
    mock_apps_push_key(' ');
    mock_apps_push_key(0x1B);
    mock_apps_push_key(0x1B);
    app_dashboard(NULL);
    CHECK_STR_EQ(mock_apps_last_command(), "coin");
    CHECK(strstr(mock_lcd_captured_row(4), "[B] Browse files") != NULL);
    CHECK(strstr(mock_lcd_captured_row(4), ">[G] Games") != NULL);
    CHECK(strstr(mock_lcd_captured_row(2), "Dice") == NULL);

    /* Ctrl-X backs out one level at a time. Trailing B must stay unread. */
    reset_app();
    mock_apps_push_key('g');
    mock_apps_push_key(0x18);
    mock_apps_push_key(0x18);
    mock_apps_push_key('b');
    mock_apps_push_key(0x1B);
    app_dashboard(NULL);
    CHECK_STR_EQ(mock_apps_last_command(), "");
    CHECK(strstr(mock_lcd_captured_row(4), ">[G] Games") != NULL);
    CHECK(strstr(mock_lcd_captured_row(LCD_ROWS - 1), "Ctrl-X") != NULL);

    /* Arrow keys navigate the same list and Enter dispatches the selection. */
    reset_app();
    mock_apps_push_key(0x0E);
    mock_apps_push_key('\r');
    mock_apps_push_key(0x1B);
    app_dashboard(NULL);
    CHECK_STR_EQ(mock_apps_last_command(), "notes");

    /* B must not launch Browse while a dashboard report is on screen. */
    const char *const reports[] = {"todo", "planner", "journal", "habits", "bookmarks"};
    for (int i = 0; i < 5; i++) {
        reset_app();
        mock_apps_push_key("dpjum"[i]);
        mock_apps_push_key('b');
        mock_apps_push_key(0x1B);
        mock_apps_push_key('q');
        app_dashboard(NULL);
        CHECK_STR_EQ(mock_apps_last_command(), reports[i]);
        CHECK(!_sys_more_enabled);
    }

    /* Search Home, open a report, dismiss it, then leave the launcher. */
    const char *queries[] = {"system info", "hardware", "packages", "todo"};
    const char *commands[] = {"sysinfo", "hw", "mpkg", "todo"};
    for (int i = 0; i < 4; i++) {
        reset_app();
        for (const char *q = queries[i]; *q; ++q)
            mock_apps_push_key(*q);
        mock_apps_push_key('\r');
        mock_apps_push_key('q');
        mock_apps_push_key(27);
        app_home(NULL);
        CHECK_EQ(mock_apps_pending_keys(), 0);
        CHECK_STR_EQ(mock_apps_last_command(), commands[i]);
        CHECK(!_sys_more_enabled);
    }

    /* Settings in Home opens the unified Control Center, not a duplicate report.
       The shell settings command remains available. */
    reset_app();
    for (const char *q = "settings"; *q; ++q)
        mock_apps_push_key(*q);
    mock_apps_push_key('\r');
    mock_apps_push_key(27);
    app_home(NULL);
    CHECK_EQ(mock_apps_pending_keys(), 0);
    CHECK_STR_EQ(mock_apps_last_command(), "control");
    CHECK(!_sys_more_enabled);

    /* Movement must never clear the physical LCD. */
    reset_app();
    const char *menu_rows[] = {"First", "Second", "Third"};
    mock_apps_push_key('j');
    mock_apps_push_key('j');
    mock_apps_push_key('k');
    mock_apps_push_key(27);
    unsigned clears = mock_lcd_clear_count();
    CHECK_EQ(ui_menu("Control", "", menu_rows, 3, 0), -1);
    CHECK_EQ(mock_lcd_clear_count(), clears);
    CHECK(strstr(mock_lcd_row(3), "> Second") != NULL);
    reset_app();
    ui_launcher_row_t menu_view_rows[] = {{"First", "?", "SYS"}, {"Second", "?", "HELP"}};
    ui_launcher_t menu_view = {.row = menu_view_rows, .count = 2};
    mock_apps_push_key('j');
    mock_apps_push_key(27);
    clears = mock_lcd_clear_count();
    CHECK_EQ(ui_launcher(&menu_view), -1);
    CHECK_EQ(mock_lcd_clear_count(), clears);
    CHECK(strstr(mock_lcd_row(4), "Second") != NULL);
    CHECK(strstr(mock_lcd_row(4), "HELP") != NULL);

    /* A category tag must never erase the launcher title. */
    reset_app();
    ui_launcher_row_t row = {"Files and storage", "?", "HELP"};
    ui_launcher_t view = {.row = &row, .count = 1, .title = "Offline Help"};
    mock_apps_push_key(27);
    CHECK_EQ(ui_launcher(&view), -1);
    CHECK(strstr(mock_lcd_row(3), "Files and storage") != NULL);
    CHECK(strstr(mock_lcd_row(3), "HELP") != NULL);

    /* Stopwatch keeps its header, live time and lap list on screen. */
    reset_app();
    mock_apps_push_key('l');
    mock_apps_push_key('q');
    app_stopwatch(NULL);
    CHECK(strstr(mock_lcd_captured_row(0), "Stopwatch") != NULL);
    CHECK(strstr(mock_lcd_captured_row(2), "00:00.000") != NULL);
    CHECK(strstr(mock_lcd_captured_row(4), "lap  1") != NULL);
    CHECK(strstr(mock_lcd_captured_row(LCD_ROWS - 1), "L lap") != NULL);

    /* The clock follows the software RTC, including the displayed day boundary. */
    int64_t saved_offset = _sys_epoch_offset_ms;
    reset_app();
    sys_set_epoch_ms(datetime_ymd_to_epoch_ms(2026, 12, 13, 0, 10, 0));
    mock_apps_push_key(0xB6);
    mock_apps_push_key('q');
    app_clock(NULL);
    CHECK(strstr(mock_lcd_captured_row(3), "Saturday, December 12, 2026") != NULL);
    CHECK(strstr(mock_lcd_captured_row(14), "-01:00") != NULL);
    CHECK(sys_now_epoch_ms() == datetime_ymd_to_epoch_ms(2026, 12, 13, 0, 10, 0));
    reset_app();
    mock_apps_push_key(0xB7);
    mock_apps_push_key('q');
    app_clock(NULL);
    CHECK(strstr(mock_lcd_captured_row(3), "Sunday, December 13, 2026") != NULL);
    CHECK(strstr(mock_lcd_captured_row(LCD_ROWS - 1), "C Calendar") != NULL);
    reset_app();
    _sys_epoch_offset_ms = 0;
    mock_apps_push_key(27);
    app_clock(NULL);
    CHECK(strstr(mock_lcd_captured_row(6), "Clock is unset") != NULL);
    _sys_epoch_offset_ms = saved_offset;

    /* Pomodoro shows the phase, countdown and quit affordance. */
    reset_app();
    mock_apps_push_key('q');
    app_pomodoro("1 1");
    CHECK(strstr(mock_lcd_captured_row(0), "Pomodoro #1  WORK") != NULL);
    CHECK(strstr(mock_lcd_captured_row(3), "01:00 remaining") != NULL);
    CHECK(strstr(mock_lcd_captured_row(LCD_ROWS - 1), "Q Quit") != NULL);
}
