/*
 * Workstation utilities: bounded SD health, offline handbook and redacted diagnostics.
 * No automated repair, credential access, networking, or report overwrite.
 */
#include "apps.h"
#include "apps/app_internal.h"
#include "apps/fs.h"
#include "core/launcher.h"
#include "fat.h"
#include "sd.h"
#include "kbd.h"
#include "metrics.h"
#include "syscall.h"
#include "ui/ui.h"
#include <stdio.h>
#include <string.h>

static void page_done(void) {
    ui_line(UI_MUTED, "Press a key to go back");
    kbd_suppress_held();
    (void)sys_getchar();
}

typedef struct { uint32_t start, key_ms, draw_ms; } health_scan_t;
static bool health_progress(uint32_t sector, uint32_t total, void *ctx) {
    health_scan_t *scan = ctx;
    uint32_t now = sys_time_ms();
    watchdog_update();
    int k = getchar_timeout_us(0);
    if (k < 0 && now - scan->key_ms >= 40u) { scan->key_ms = now; k = kbd_getc(); }
    if (k == 3 || k == 27 || k == 'q' || k == 'Q') return false;
    unsigned percent = (unsigned)((uint64_t)sector * 100u / total);
    if (now - scan->draw_ms >= 2000u) {
        char line[64];
        scan->draw_ms = now;
        unsigned long eta = sector ? (unsigned long)((uint64_t)(now-scan->start)*(total-sector)/sector/1000u) : 0;
        snprintf(line, sizeof line, "FAT: %u%%, ETA %lus", percent, eta);
        print_line(line);
    }
    return true;
}

static void sd_health(void) {
    fat_health_t h;
    uint32_t now = sys_time_ms();
    health_scan_t scan = {now, now-40u, now};
    print_line("Read-only FAT check; Q cancels.");
    sd_media_fast_begin();
    fat_result_t r = fat_scan_health(&h, health_progress, &scan);
    sd_media_fast_end();
    if (r != FAT_OK) {
        sys_print("SD check incomplete: "); print_line(fat_result_str(r)); return;
    }
    char line[64];
    snprintf(line, sizeof line, "FAT copies: %u; sectors: %lu", h.fat_copies,
             (unsigned long)h.sectors_checked); print_line(line);
    snprintf(line, sizeof line, "Invalid links: %lu; bad clusters: %lu",
             (unsigned long)h.invalid_links, (unsigned long)h.bad_clusters); print_line(line);
    snprintf(line, sizeof line, "Mirror mismatches: %lu", (unsigned long)h.mirror_mismatches);
    print_line(line);
    if (h.invalid_links || h.bad_clusters || h.mirror_mismatches)
        print_line("Issues found. Back up offline; do not repair here.");
    else print_line("No issues in checked allocation entries.");
    print_line("Not a complete fsck or media test.");
}

static bool confirm_storage(const char *title, const char *subtitle) {
    const char *rows[] = {"Cancel", "Continue"};
    return ui_menu(title, subtitle, rows, 2, 0) == 1;
}

void app_sdman(const char *arg) {
    const char *opt = skip_ws(arg);
    if (*opt) {
        if (ci_eq(opt, "usage")) app_df("full");
        else if (ci_eq(opt, "check")) sd_health();
        else print_line("usage: sdman [usage|check]");
        return;
    }
    const char *rows[] = {"U  Storage usage", "C  Read-only FAT health",
                          "B  Browse files", "L  List backup", "S  Create backup",
                          "R  Restore missing files", "Back"};
    for (;;) {
        fat_usage_t geo;
        const char *status = fat_geometry(&geo) == FAT_OK ?
                             (geo.fat32 ? "FAT32 mounted" : "FAT16 mounted") : "SD unavailable";
        int pick = ui_menu_accel("SD Card Manager", status, rows, "UCBLSRX", 7, 0);
        if (pick < 0 || pick == 6) break;
        sys_clear();
        if (pick == 2) { app_browse("/"); continue; }
        if (pick == 0) app_df("full");
        else if (pick == 1) sd_health();
        else if (pick == 3) app_backup("list");
        else if (pick == 4) {
            print_line("On-card backup is not a full card copy.");
            print_line("Legacy Wi-Fi credentials may be included.");
            page_done();
            if (!confirm_storage("Create /BACKUP", "Does not replace files")) continue;
            sys_clear(); app_backup("create");
        } else if (pick == 5) {
            if (!confirm_storage("Restore /BACKUP", "Missing files only")) continue;
            sys_clear(); app_backup("restore");
        }
        page_done();
    }
    sys_clear();
}

typedef struct { const char *title, *keywords, *body; } guide_topic_t;
static const guide_topic_t topics[] = {
 {"Getting started", "boot startx home desktop", "RASH is the command shell.\nstartx opens Burrows Micro.\nF opens Quick Launch from desktop.\nhome searches installed applications.\nEsc returns to the previous screen.\n"},
 {"Control Center", "settings prefs volume theme wifi battery", "control opens the Control Center.\nEnter changes the selected setting.\nSave and close commits preferences.\nWi-Fi actions apply immediately;\nPico 2 W is required for Wi-Fi.\n"},
 {"Files and storage", "sdman fat df browse copy backup restore", "sdman opens the SD Card Manager.\nsdman usage scans free space.\nsdman check reads FAT allocation.\nIt is not a full fsck; never repairs.\nbackup restore adds missing files.\nCopy backups off the SD card.\n"},
 {"Quick Launch", "quick pins favorites recent launcher", "F at the desktop opens Quick Launch.\n1-6 launch pinned built-in apps.\nP pins an app; U removes a pin.\nR lists recently opened built-ins.\nquick list shows saved pins.\nquick pin notes adds Notes.\n"},
 {"Help and RASH", "help man shell search commands", "help lists shell command groups.\nhelp -k KEYWORD searches commands.\nman COMMAND gives command help.\nTab completes shell command names.\nUse | more to page long output.\n"},
 {"Diagnostics", "diagnostics export memory battery health", "diagnostics opens system tools.\ndiagnostics show gives a live report.\ndiagnostics export creates DIAGnnnn.TXT.\nReports exclude names, network IDs,\ncredentials and document contents.\n"},
 {"Documents and editor", "notes edit browse snapshot recovery", "notes opens your notes.\nbrowse opens the file browser.\nedit -f FILE opens a full-screen editor.\nsnapshot save FILE saves a copy.\nAvoid removing SD during a save.\n"},
 {"Network and audio", "wifi radio mp3 music sound", "Pico 2 W supports Wi-Fi.\nUse Control Center for connections.\nUse help -k radio for Internet Radio.\nLocal MP3 support depends on board.\nVolume and alerts are in control.\n"},
 {"Programming", "basic tinyc tcc forth pilot bite", "Use basic, tcc, forth or pilot.\nRead man COMMAND for shell help.\nNative BITE apps are trusted code.\nOnly run apps from trusted sources.\n"},
};
void app_guide(const char *arg) {
    char query[24] = "";
    snprintf(query, sizeof query, "%s", skip_ws(arg));
    int selected = 0;
    for (;;) {
        ui_launcher_row_t rows[sizeof topics / sizeof topics[0]];
        int indices[sizeof topics / sizeof topics[0]];
        int count = 0;
        for (size_t i = 0; i < sizeof topics / sizeof topics[0]; ++i)
            if (!*query || launcher_match(query, topics[i].title) >= 0 ||
                launcher_match(query, topics[i].keywords) >= 0) {
                indices[count] = (int)i;
                rows[count++] = (ui_launcher_row_t){topics[i].title,"?","HELP"};
            }
        if (!count) rows[0] = (ui_launcher_row_t){"No matches","",""};
        bool changed = false;
        ui_launcher_t view = {.row=rows,.count=count?count:1,.query=query,.selected=selected,
            .query_changed=&changed,.query_out=query,.query_capacity=sizeof query,.commands=true,
            .title="Offline Help",.footer="Filter  Enter read  Esc back"};
        int pick = ui_launcher(&view);
        selected = view.selected;
        if (changed) { selected=0; continue; }
        if (pick < 0) break;
        if (pick >= count) continue;
        sys_clear();
        ui_title(topics[indices[pick]].title);
        sys_print(topics[indices[pick]].body);
        page_done();
    }
    sys_clear();
}

static int diag_report(char *out, size_t cap) {
    runtime_metrics_t s;
    metrics_snapshot(&s);
    fat_usage_t geo;
    bool mounted = fat_geometry(&geo) == FAT_OK;
#if defined(PICO_CYW43_SUPPORTED)
    const char *board = "Pico 2 W (RP2350)";
#elif defined(PICO_RP2350A) || defined(PICO_RP2350)
    const char *board = "Pico 2 (RP2350)";
#else
    const char *board = "Pico (RP2040)";
#endif
    char battery[24];
    if (s.battery_percent <= 100)
        snprintf(battery,sizeof battery,"%u%%%s",s.battery_percent,s.battery_charging?" charging":"");
    else snprintf(battery,sizeof battery,"unavailable");
    return snprintf(out, cap,
        "Satchel/OS %s diagnostics\nBoard: %s\nUptime: %lu s\n"
        "Heap free/min: %lu/%lu bytes\nStack used/total: %lu/%lu bytes\n"
        "Open handles: %lu system / %lu app\nRAM disk: %lu/%lu bytes\n"
        "SD: %s\nSD capacity: %llu KiB\nSD read/write: %lu/%lu KiB/s\n"
        "Battery: %s\nKeyboard: %s (%lu errors)\n"
        "No credentials, names, or file data included.\n",
        PICOOS_VERSION,board,(unsigned long)(sys_time_ms()/1000u),
        (unsigned long)s.heap_free_bytes,(unsigned long)s.heap_min_free_bytes,
        (unsigned long)s.stack_high_water_bytes,(unsigned long)s.stack_total_bytes,
        (unsigned long)s.sys_open_handles,(unsigned long)s.mapp_open_handles,
        (unsigned long)s.ramdisk_used_bytes,(unsigned long)s.ramdisk_capacity_bytes,
        mounted?(geo.fat32?"FAT32":"FAT16"):"not mounted",
        (unsigned long long)(mounted?geo.total_bytes/1024:0),
        (unsigned long)s.sd_read_kib_per_second,(unsigned long)s.sd_write_kib_per_second,
        battery,kbd_controller_ok()?"OK":"fault",(unsigned long)kbd_controller_errors());
}

static void diag_show(bool save) {
    char text[768];
    int n = diag_report(text, sizeof text);
    if (n < 0 || (size_t)n >= sizeof text) { print_line("diagnostics: report too long"); return; }
    if (!save) { sys_print(text); return; }
    for (unsigned i = 1; i <= 9999; ++i) {
        watchdog_update();
        char path[16];
        snprintf(path, sizeof path, "/DIAG%04u.TXT", i);
        fat_result_t r = fat_create(path, (const uint8_t *)text, (uint32_t)n);
        if (r == FAT_ERR_EXISTS) continue;
        if (r != FAT_OK) { sys_print("diagnostics: "); print_line(fat_result_str(r)); return; }
        sys_print("Diagnostic report saved: "); print_line(path); return;
    }
    print_line("diagnostics: all report names in use");
}

/* Explicitly chosen static patterns; no timed transitions or flashing.
   A key returns to the menu instead of advancing to another full color. */
static void display_patterns(void) {
    const char *rows[] = {"White", "Black", "Red", "Green", "Blue", "Grid", "Back"};
    const uint32_t colors[] = {LCD_WHITE, LCD_BLACK, LCD_RGB(255, 0, 0),
                              LCD_RGB(0, 255, 0), LCD_RGB(0, 0, 255)};
    for (;;) {
        int pick = ui_menu_accel("Display diagnostics", "Select pattern; key returns",
                                 rows, "WKRGBDX", 7, 0);
        if (pick < 0 || pick >= 6) break;
        bool cursor = lcd_cursor_enabled(), block = lcd_cursor_is_block();
        lcd_cursor_enable(false, false);
        if (pick < 5) lcd_fill(colors[pick]);
        else {
            lcd_fill(LCD_BLACK);
            for (unsigned x = 0; x < LCD_WIDTH; x += 16)
                lcd_draw_vline(x, 0, LCD_HEIGHT, LCD_WHITE);
            for (unsigned y = 0; y < LCD_HEIGHT; y += 16)
                lcd_draw_hline(0, y, LCD_WIDTH, LCD_WHITE);
        }
        kbd_suppress_held();
        (void)sys_getchar();
        kbd_suppress_held();
        ui_clear();
        lcd_cursor_enable(cursor, block);
    }
    ui_clear();
}

void app_diagnostics(const char *arg) {
    const char *opt = skip_ws(arg);
    if (*opt) {
        if (ci_eq(opt,"show")) diag_show(false);
        else if (ci_eq(opt,"export")) diag_show(true);
        else if (ci_eq(opt,"display")) display_patterns();
        else print_line("usage: diagnostics [show|export|display]");
        return;
    }
    const char *rows[] = {"S  Live summary", "D  Detailed system metrics", "E  Export safe report", "P  Display patterns", "Back"};
    for (;;) {
        int pick = ui_menu_accel("Diagnostics","Local only",rows,"SDEPX",5,0);
        if (pick < 0 || pick == 4) break;
        if (pick == 3) { display_patterns(); continue; }
        sys_clear();
        if (pick == 1) sys_show_info();
        else diag_show(pick == 2);
        page_done();
    }
    sys_clear();
}
