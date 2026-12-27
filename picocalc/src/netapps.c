/*
 * netapps.c — Network utilities and programs for Satchel/OS
 *
 * Only compiled when PICO_CYW43_SUPPORTED is defined (Pico 2W).
 * All commands are prefixed net_app_ and registered in the main dispatch.
 */

#ifdef PICO_CYW43_SUPPORTED

#include "net.h"
#include "core1.h"
#include "apps.h"
#include "metrics.h"
#include "core/jobs.h"
#include "core/remote_console.h"
#include "hardware/clocks.h"
#include "syscall.h"
#include "lcd.h"
#include "ui/ui.h"
#include "kbd.h"
#include "credential_vault.h"
#include "core/sha256.h"
#include "core/navigator.h"
#include "core/hblink_catalog.h"
#include "core/hb_life.h"
#include "core/wifi_scan_list.h"
#include "core/wifi_startup.h"
#include "mbedtls/platform_util.h"
#include "hardware/watchdog.h"

#include "pico/stdlib.h"
#include "pico/error.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>

/* Saved WiFi credentials for reconnect */
static char _wifi_ssid[33]  = "";


/* Multi-AP saved-network store. Each entry is "SSID\tPASS\n".
 * Persisted to /WIFI.CFG. Boot-time auto-connect tries each in order. */
#define WIFI_AP_MAX 4
typedef struct {
    char ssid[33];
    char pass[65];
    bool used;
} _wifi_ap_t;
static _wifi_ap_t _wifi_aps[WIFI_AP_MAX];
static bool _wifi_vault_loaded;

#define WIFI_CFG_FILE "/WIFI.CFG"

/* Forward — defined in fat.h */
#include "fat.h"

static bool _wifi_ap_save(void) {
    return credential_vault_save(_wifi_aps, sizeof _wifi_aps);
}

static void _wifi_ap_load(void) {
    int rc = credential_vault_load(_wifi_aps, sizeof _wifi_aps);
    if (rc < 0) { sys_print("WiFi vault unavailable or invalid.\n"); return; }
    if (rc == 0) {
        for (int i=0;i<WIFI_AP_MAX;i++) {
            _wifi_aps[i].ssid[32]=0; _wifi_aps[i].pass[64]=0;
        }
        fat_file_t old;
        if (fat_open(WIFI_CFG_FILE,&old)==FAT_OK && fat_unlink(WIFI_CFG_FILE)!=FAT_OK)
            sys_print("Warning: legacy WiFi file could not be removed.\n");
        return;
    }
    fat_file_t f;
    if (fat_open(WIFI_CFG_FILE, &f) != FAT_OK) return;
    char buf[(33 + 65 + 4) * WIFI_AP_MAX + 4] = {0};
    if(f.size >= sizeof buf) { sys_print("Invalid legacy WiFi file.\n"); return; }
    int32_t got = fat_read(&f, buf, sizeof buf - 1);
    if (got <= 0 || (uint32_t)got != f.size) goto cleanup;
    int idx = 0;
    char *line = buf;
    while (line && *line && idx < WIFI_AP_MAX) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        char *tab = strchr(line, '\t');
        if (tab) {
            *tab = 0;
            snprintf(_wifi_aps[idx].ssid, sizeof _wifi_aps[idx].ssid, "%.32s", line);
            snprintf(_wifi_aps[idx].pass, sizeof _wifi_aps[idx].pass, "%.64s", tab+1);
            _wifi_aps[idx++].used = true;
        }
        line = nl ? nl+1 : NULL;
    }
    if (idx && _wifi_ap_save()) {
        if (fat_unlink(WIFI_CFG_FILE)==FAT_OK)
            sys_print("WiFi credentials migrated to onboard vault.\n");
        else sys_print("Warning: legacy WiFi file could not be removed.\n");
    } else {
        mbedtls_platform_zeroize(_wifi_aps,sizeof _wifi_aps);
        sys_print("WiFi vault migration failed; legacy file retained.\n");
    }
cleanup:
    mbedtls_platform_zeroize(buf,sizeof buf);
}

static bool _wifi_ap_remember(const char *ssid, const char *pass) {
    if (!ssid || !*ssid) return false;
    /* If already present, move to front (LRU). */
    int found = -1;
    for (int i = 0; i < WIFI_AP_MAX; i++) {
        if (_wifi_aps[i].used && strcmp(_wifi_aps[i].ssid, ssid) == 0) {
            found = i; break;
        }
    }
    _wifi_ap_t entry;
    memset(&entry, 0, sizeof entry);
    snprintf(entry.ssid, sizeof entry.ssid, "%s", ssid);
    snprintf(entry.pass, sizeof entry.pass, "%s", pass ? pass : "");
    entry.used = true;

    if (found > 0) {
        /* Shift down */
        for (int i = found; i > 0; i--) _wifi_aps[i] = _wifi_aps[i-1];
        _wifi_aps[0] = entry;
    } else if (found < 0) {
        /* Push to front, drop oldest */
        for (int i = WIFI_AP_MAX - 1; i > 0; i--) _wifi_aps[i] = _wifi_aps[i-1];
        _wifi_aps[0] = entry;
    } else {
        _wifi_aps[0] = entry;
    }
    mbedtls_platform_zeroize(&entry,sizeof entry);
    return _wifi_ap_save();
}

static void _wifi_ensure_loaded(void) {
    if (!_wifi_vault_loaded) { _wifi_ap_load(); _wifi_vault_loaded=true; }
}

/* Only try the most recently remembered network once at startup; do not
 * stall the shell through the longer manual multi-network retry sequence. */
void net_app_wifi_startup(void) {
    if (!wifi_startup_enabled() || net_is_connected()) return;
    _wifi_ensure_loaded();
    for (int i=0;i<WIFI_AP_MAX;i++) {
        if (!_wifi_aps[i].used) continue;
        sys_print("WiFi: startup connection (up to 30 s)...\n");
        int rc=net_init();
        if (rc==0) rc=net_wifi_connect(_wifi_aps[i].ssid,
            _wifi_aps[i].pass[0]?_wifi_aps[i].pass:NULL,30000);
        if (rc==0 && net_is_connected()) {
            snprintf(_wifi_ssid,sizeof _wifi_ssid,"%.32s",_wifi_aps[i].ssid);
            sys_print("WiFi: startup connected.\n");
        } else {
            net_wifi_disconnect();
            sys_print("WiFi: startup unavailable; use wifi reconnect.\n");
        }
        return;
    }
    sys_print("WiFi: startup enabled but no saved network.\n");
}

/* Public: try to connect to any saved AP (returns 0 on success). */
int net_app_wifi_autoconnect(void) {
    _wifi_ensure_loaded();
    bool any = false;
    for (int i=0;i<WIFI_AP_MAX;i++) if (_wifi_aps[i].used) any=true;
    if (!any) return -1;
    if (net_is_connected()) return 0;
    if (net_init() < 0) { sys_print("WiFi: initialization failed.\n"); return -1; }
    bool rejected[WIFI_AP_MAX]={0};
    for (int attempt=0;attempt<3;attempt++) {
        bool tried=false;
        for (int i=0;i<WIFI_AP_MAX;i++) {
            if (!_wifi_aps[i].used || rejected[i]) continue;
            tried=true;
            char msg[96];
            snprintf(msg,sizeof msg,"WiFi: %.32s (attempt %d/3)\n",_wifi_aps[i].ssid,attempt+1);
            sys_print(msg);
            watchdog_update();
            int rc=net_wifi_connect(_wifi_aps[i].ssid,
                                    _wifi_aps[i].pass[0] ? _wifi_aps[i].pass : NULL,30000);
            if (rc==0 && net_is_connected()) {
                snprintf(_wifi_ssid,sizeof _wifi_ssid,"%.32s",_wifi_aps[i].ssid);
                return 0;
            }
            if (rc==PICO_ERROR_BADAUTH) rejected[i]=true;
            snprintf(msg,sizeof msg,"WiFi: %s (rc=%d)\n",
                     rc==PICO_ERROR_BADAUTH?"authentication rejected":
                     rc==PICO_ERROR_TIMEOUT?"association/DHCP timed out":"connection failed",rc);
            sys_print(msg);
            net_wifi_disconnect();
            for(int j=0;j<40;j++){watchdog_update();net_poll();sleep_ms(50);}
        }
        if(!tried) break;
    }
    return -1;
}

/* ============================================================
 * Helper: read a line from keyboard (blocking, with echo)
 * ============================================================ */
#include "net_readline_impl.h"

static void wifi_password_draw(const char *pass, bool visible, bool initial) {
    static bool previous_visible;
    char row[LCD_COLS + 1];
    if (initial) {
        ui_clear();
        ui_header("Wi-Fi Setup", "");
        ui_row(2, "Enter network password:", UI_TEXT);
        memset(row, '-', LCD_COLS);
        row[0] = row[LCD_COLS - 1] = '+';
        row[LCD_COLS] = 0;
        ui_row(4, row, UI_BORDER);
        ui_row(6, row, UI_BORDER);
        ui_row(8, "Ctrl+T: show/hide password", UI_TEXT);
        ui_footer("Enter connect    Esc cancel");
    }
    if (initial || previous_visible != visible)
        ui_row(3, visible ? "VISIBLE" : "Hidden (masked)", UI_TEXT);
    previous_visible = visible;

    /* Reserve the side borders and a cursor; scroll the tail for long PSKs.
       Render only to the LCD, never to the serial console. */
    unsigned len = strlen(pass), cap = LCD_COLS - 3;
    unsigned start = len > cap ? len - cap : 0;
    unsigned n = len - start;
    memset(row, ' ', LCD_COLS);
    row[0] = row[LCD_COLS - 1] = '|';
    row[LCD_COLS] = 0;
    for (unsigned i = 0; i < n; ++i) row[1+i] = visible ? pass[start+i] : '*';
    row[1+n] = '_';
    ui_row(5, row, UI_TEXT);
    mbedtls_platform_zeroize(row, sizeof row);
}

static int wifi_password(char *pass, int cap) {
    bool old = ui_fullscreen();
    ui_set_fullscreen(true);
    int count = _net_password_read(pass, cap, wifi_password_draw);
    ui_clear();
    ui_set_fullscreen(old);
    if (count < 0) sys_print("Password cancelled or too long.\n");
    return count;
}

/* ============================================================
 * wifi — connect, disconnect, scan, status
 * ============================================================ */
static void _scan_collect_cb(const char *ssid, int rssi, int auth, void *ctx) {
    wifi_scan_add((wifi_scan_list *)ctx, ssid, rssi, auth);
}

static void _scan_networks(wifi_scan_list *list) {
    memset(list,0,sizeof *list);
    sys_print("Scanning WiFi networks...\n");
    if (net_init()<0) { sys_print("WiFi init failed\n"); return; }
    int rc=net_wifi_scan(_scan_collect_cb,list);
    if (rc==PICO_ERROR_TIMEOUT) sys_print("Scan timed out; partial results.\n");
    else if (rc==PICO_ERROR_RESOURCE_IN_USE) sys_print("Previous scan still active.\n");
    else if (rc!=0) sys_print("WiFi scan failed.\n");
    for (unsigned i=0;i<list->count;i++) {
        const wifi_scan_row *row=&list->rows[i];
        const char *auth=row->auth==0?"OPEN":row->auth==2?"WPA":row->auth==3?"WPA2":"SECURED";
        char name[33], line[64];
        wifi_scan_display(name,row->ssid);
        snprintf(line,sizeof line,"%u. %s\n   %d dBm %s\n",i+1,name,row->rssi,auth);
        sys_print(line);
    }
    if (!list->count) sys_print("No visible networks.\n");
    else if (list->count==WIFI_SCAN_MAX) sys_print("Top 8 shown; M for others.\n");
}

static bool _wifi_pick(char *ssid) {
    wifi_scan_list list;
    for (;;) {
        _scan_networks(&list);
        for (;;) {
            char choice[16]={0};
            if (_net_readline("Number, R=rescan, M=manual, 0=cancel: ",choice,sizeof choice,false)<0) return false;
            int n=wifi_scan_choice(choice,list.count);
            if (!n) return false;
            if (n==-1) break;
            if (n==-2) return _net_readline("SSID: ",ssid,33,false)>=0 && *ssid;
            if (n>0) { memcpy(ssid,list.rows[n-1].ssid,33); return true; }
            sys_print("Invalid selection. Try again.\n");
        }
    }
}

void net_app_wifi(const char *arg) {
    if (!arg || !*arg) {
        /* Show status */
        if (net_is_connected()) {
            net_ifinfo_t info;
            net_get_ifinfo(&info);
            char ip[16];
            net_ip_to_str(info.ip, ip, sizeof ip);
            char line[80];
            snprintf(line, sizeof line, "Connected to: %s  IP: %s", _wifi_ssid, ip);
            sys_print(line);
            sys_putchar('\n');
        } else {
            sys_print("WiFi: not connected\n");
        }
        sys_print("Usage: wifi connect|reconnect|once|disconnect|scan|status|saved|forget|startup|vault-reset|diag\n");
        sys_print("  Credentials saved in onboard encrypted vault.\n");
        return;
    }

    if (!strcmp(arg, "diag") || !strncmp(arg, "diag ", 5)) {
        const char *rest = arg + 4;
        while (*rest == ' ') rest++;
        if (*rest) {
            if (!strcmp(rest, "on")) net_set_diag(true);
            else if (!strcmp(rest, "off")) net_set_diag(false);
            else {
                sys_print("Usage: wifi diag [on|off]\n");
                return;
            }
        }
        sys_print(net_diag_enabled() ? "WiFi diagnostic trace: on\n"
                                     : "WiFi diagnostic trace: off\n");
        return;
    }

    if (!strcmp(arg,"startup") || !strcmp(arg,"startup on") ||
        !strcmp(arg,"startup off")) {
        if (strcmp(arg,"startup")) {
            bool on=!strcmp(arg,"startup on");
            if (!wifi_startup_set(on)) {
                sys_print("WiFi: startup preference not saved; check SD.\n");
                return;
            }
        }
        sys_print(wifi_startup_enabled() ? "WiFi startup: on\n" :
                                          "WiFi startup: off (on demand)\n");
        return;
    }

    if (!strcmp(arg, "scan")) {
        wifi_scan_list list;
        _scan_networks(&list);
        sys_print("Use wifi connect or wifi once to select.\n");
        return;
    }

    if (!strcmp(arg,"reconnect")) {
        if (net_app_wifi_autoconnect()==0) {
            net_ifinfo_t info;
            char ip[16];
            if(net_get_ifinfo(&info)==0) {
                net_ip_to_str(info.ip,ip,sizeof ip);
                sys_print("WiFi connected. IP: ");sys_print(ip);sys_putchar(10);
            } else sys_print("WiFi connected.\n");
        } else sys_print("WiFi: no saved network reachable.\n");
        return;
    }

    if (!strcmp(arg, "disconnect")) {
        net_wifi_disconnect();
        sys_print("WiFi disconnected\n");
        return;
    }

    if (!strncmp(arg, "forget", 6)) {
        const char *rest = arg + 6;
        while (*rest == ' ') rest++;
        if (!*rest) {
            sys_print("Usage: wifi forget <SSID>\n");
            return;
        }
        _wifi_ensure_loaded();
        bool found = false;
        for (int i = 0; i < WIFI_AP_MAX; i++) {
            if (_wifi_aps[i].used && strcmp(_wifi_aps[i].ssid, rest) == 0) {
                mbedtls_platform_zeroize(&_wifi_aps[i],sizeof _wifi_aps[i]);
                found = true;
            }
        }
        if (found) { sys_print(_wifi_ap_save() ? "Forgotten.\n" : "Vault write failed; forget not persisted.\n"); }
        else sys_print("wifi: SSID not in saved list\n");
        return;
    }

    if (!strcmp(arg, "saved")) {
        _wifi_ensure_loaded();
        bool any = false;
        for (int i = 0; i < WIFI_AP_MAX; i++) {
            if (!_wifi_aps[i].used) continue;
            char line[80];
            snprintf(line, sizeof line, "  %d. %.40s", i + 1, _wifi_aps[i].ssid);
            sys_print(line); sys_putchar('\n');
            any = true;
        }
        if (!any) sys_print("  (no saved networks)\n");
        return;
    }

    if (!strcmp(arg, "status")) {
        if (net_is_connected()) {
            net_ifinfo_t info;
            net_get_ifinfo(&info);
            char ip[16], gw[16], nm[16], dns[16];
            net_ip_to_str(info.ip, ip, sizeof ip);
            net_ip_to_str(info.gateway, gw, sizeof gw);
            net_ip_to_str(info.netmask, nm, sizeof nm);
            net_ip_to_str(info.dns, dns, sizeof dns);
            char line[80];
            snprintf(line, sizeof line, "SSID:    %s", _wifi_ssid);
            sys_print(line); sys_putchar('\n');
            snprintf(line, sizeof line, "IP:      %s", ip);
            sys_print(line); sys_putchar('\n');
            snprintf(line, sizeof line, "Netmask: %s", nm);
            sys_print(line); sys_putchar('\n');
            snprintf(line, sizeof line, "Gateway: %s", gw);
            sys_print(line); sys_putchar('\n');
            snprintf(line, sizeof line, "DNS:     %s", dns);
            sys_print(line); sys_putchar('\n');
        } else {
            sys_print("WiFi: not connected\n");
        }
        return;
    }

    if (!strcmp(arg,"vault-reset")) {
        char confirm[12]={0};
        if (_net_readline("Type ERASE to destroy saved WiFi credentials: ",confirm,sizeof confirm,false)<0 || strcmp(confirm,"ERASE")) return;
        if (credential_vault_reset()) {
            mbedtls_platform_zeroize(_wifi_aps,sizeof _wifi_aps);
            _wifi_vault_loaded=true;
            (void)fat_unlink(WIFI_CFG_FILE);
            sys_print("Onboard WiFi vault erased.\n");
        } else sys_print("Vault erase failed.\n");
        return;
    }
    if (!strcmp(arg,"connect") || !strcmp(arg,"once") ||
        !strcmp(arg,"connect manual") || !strcmp(arg,"once manual")) {
        bool remember = !strncmp(arg,"connect",7), manual = strstr(arg," manual")!=NULL;
        if (remember) _wifi_ensure_loaded();
        char ssid[33] = "", pass[65] = "";
        bool selected=manual ? _net_readline("SSID: ",ssid,sizeof ssid,false)>=0 && *ssid : _wifi_pick(ssid);
        if (!selected || wifi_password(pass,sizeof pass)<0) {
            mbedtls_platform_zeroize(pass,sizeof pass); return;
        }

        sys_print("Connecting to ");
        char printable[33]; wifi_scan_display(printable,ssid);
        sys_print(printable);
        sys_print("...\n");

        if (net_init() < 0) { sys_print("WiFi init failed\n"); mbedtls_platform_zeroize(pass,sizeof pass); return; }
        int rc = net_wifi_connect(ssid, pass[0] ? pass : NULL, 30000);
        if (rc == 0) {
            strncpy(_wifi_ssid, ssid, sizeof _wifi_ssid - 1);
            _wifi_ssid[sizeof _wifi_ssid - 1] = '\0';
            bool saved = remember && _wifi_ap_remember(ssid, pass);
            net_ifinfo_t info;
            net_get_ifinfo(&info);
            char ip[16], gw[16];
            net_ip_to_str(info.ip, ip, sizeof ip);
            net_ip_to_str(info.gateway, gw, sizeof gw);
            sys_print("Connected! IP: ");
            sys_print(ip);
            sys_print("  Gateway: ");
            sys_print(gw);
            sys_putchar('\n');
            sys_print(!remember ? "Credentials not saved.\n" : saved ? "Credentials saved to onboard vault.\n" : "Vault write failed; credentials not persisted.\n");
        } else {
            const char *why = "generic";
            if (rc == PICO_ERROR_BADAUTH)          why = "bad auth";
            else if (rc == PICO_ERROR_CONNECT_FAILED) why = "connect failed";
            else if (rc == PICO_ERROR_TIMEOUT)     why = "timeout";
            char detail[80];
            snprintf(detail, sizeof detail, "Connection failed: %s (SDK rc=%d)\n",
                     why, rc);
            sys_print(detail);
        }
        mbedtls_platform_zeroize(pass,sizeof pass);
        return;
    }

    sys_print("wifi: unknown subcommand\n");
    sys_print("Usage: wifi connect|reconnect|once|disconnect|scan|status|saved|forget|startup|vault-reset|diag\n");
}

/* ============================================================
 * ping — ICMP echo
 * ============================================================ */
void net_app_ping(const char *arg) {
    if (!arg || !*arg) {
        sys_print("Usage: ping <host> [count]\n");
        return;
    }
    if (!net_is_connected()) {
        sys_print("ping: not connected to WiFi\n");
        return;
    }

    char host[128] = "";
    int count = 4;
    const char *sp = strchr(arg, ' ');
    if (sp) {
        size_t hlen = (size_t)(sp - arg);
        if (hlen > 127) hlen = 127;
        memcpy(host, arg, hlen);
        host[hlen] = '\0';
        count = atoi(sp + 1);
        if (count < 1) count = 1;
        if (count > 20) count = 20;
    } else {
        strncpy(host, arg, 127);
        host[127] = '\0';
    }

    sys_print("Resolving ");
    sys_print(host);
    sys_print("...\n");

    uint32_t ip;
    if (net_dns_resolve(host, &ip, 5000) < 0) {
        sys_print("ping: DNS resolution failed\n");
        return;
    }

    char ipstr[16];
    net_ip_to_str(ip, ipstr, sizeof ipstr);
    char line[80];
    snprintf(line, sizeof line, "PING %s (%s): %d packets", host, ipstr, count);
    sys_print(line);
    sys_putchar('\n');

    int ok = net_ping(ip, count, 3000);
    snprintf(line, sizeof line, "%d/%d packets received", ok, count);
    sys_print(line);
    sys_putchar('\n');
}

/* ============================================================
 * ifconfig — show network interface info
 * ============================================================ */
void net_app_ifconfig(const char *arg) {
    (void)arg;
    if (!net_is_connected()) {
        sys_print("wlan0: DOWN\n");
        return;
    }
    net_ifinfo_t info;
    net_get_ifinfo(&info);
    char ip[16], gw[16], nm[16], dns[16];
    net_ip_to_str(info.ip, ip, sizeof ip);
    net_ip_to_str(info.gateway, gw, sizeof gw);
    net_ip_to_str(info.netmask, nm, sizeof nm);
    net_ip_to_str(info.dns, dns, sizeof dns);

    char line[80];
    snprintf(line, sizeof line, "wlan0: UP  SSID: %s", _wifi_ssid);
    sys_print(line); sys_putchar('\n');
    snprintf(line, sizeof line, "  inet %s  netmask %s", ip, nm);
    sys_print(line); sys_putchar('\n');
    snprintf(line, sizeof line, "  gateway %s  dns %s", gw, dns);
    sys_print(line); sys_putchar('\n');
}

/* ============================================================
 * ntp — synchronize time from NTP server
 * ============================================================ */
void net_app_ntp(const char *arg) {
    if (!net_is_connected()) {
        sys_print("ntp: not connected to WiFi\n");
        return;
    }

    const char *server = (arg && *arg) ? arg : "pool.ntp.org";
    sys_print("Syncing time from ");
    sys_print(server);
    sys_print("...\n");

    if (net_ntp_sync(server, 5000) == 0) {
        int h, m, s, yr, mo, dy;
        net_ntp_time(&h, &m, &s);
        net_ntp_date(&yr, &mo, &dy);
        char line[64];
        snprintf(line, sizeof line, "Time: %04d-%02d-%02d %02d:%02d:%02d UTC",
                 yr, mo, dy, h, m, s);
        sys_print(line);
        sys_putchar('\n');

        /* Convert to epoch ms (UTC) using days-from-civil algorithm */
        int y = yr - (mo <= 2);
        int era = (y >= 0 ? y : y - 399) / 400;
        unsigned yoe = (unsigned)(y - era * 400);
        unsigned doy = (153u * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + dy - 1;
        unsigned doe = yoe * 365u + yoe/4 - yoe/100 + doy;
        int64_t days = (int64_t)era * 146097 + (int64_t)doe - 719468;
        int64_t secs = days * 86400 + (int64_t)h * 3600 + (int64_t)m * 60 + s;
        sys_set_epoch_ms(secs * 1000);
        sys_print("RTC set from NTP.\n");
    } else {
        sys_print("NTP sync failed\n");
    }
}

/* ============================================================
 * dns — resolve a hostname
 * ============================================================ */
void net_app_dns(const char *arg) {
    if (!arg || !*arg) {
        sys_print("Usage: dns <hostname>\n");
        return;
    }
    if (!net_is_connected()) {
        sys_print("dns: not connected to WiFi\n");
        return;
    }

    uint32_t ip;
    if (net_dns_resolve(arg, &ip, 5000) == 0) {
        char ipstr[16];
        net_ip_to_str(ip, ipstr, sizeof ipstr);
        sys_print(arg);
        sys_print(" -> ");
        sys_print(ipstr);
        sys_putchar('\n');
    } else {
        sys_print("dns: resolution failed\n");
    }
}

/* ============================================================
 * fetch — HTTP GET and display body
 * ============================================================ */
typedef struct {
    char host[128];
    char path[256];
    uint16_t port;
    bool tls;
} _http_url_t;

static bool _http_parse_url(const char *url, _http_url_t *out) {
    if (!url || !*url || !out) return false;
    memset(out, 0, sizeof *out);
    out->port = 80;
    out->path[0] = '/';
    out->path[1] = '\0';

    const char *p = url;
    if (strncmp(p, "https://", 8) == 0) {
        out->tls = true;
        out->port = 443;
        p += 8;
    } else if (strncmp(p, "http://", 7) == 0) {
        p += 7;
    } else if (strstr(p, "://")) {
        return false;
    }

    const char *space = strchr(p, ' ');
    const char *path = strchr(p, '/');
    if (space && (!path || space < path)) path = space;
    size_t host_len = path ? (size_t)(path - p) : strlen(p);
    if (host_len == 0 || host_len >= sizeof out->host) return false;
    memcpy(out->host, p, host_len);
    out->host[host_len] = '\0';
    if (path) {
        while (*path == ' ') path++;
        if (*path) {
            strncpy(out->path, path, sizeof out->path - 1);
            out->path[sizeof out->path - 1] = '\0';
        }
    }

    char *colon = strrchr(out->host, ':');
    if (colon) {
        if (strchr(out->host, ']')) return false;
        char *end = NULL;
        unsigned long parsed = strtoul(colon + 1, &end, 10);
        if (end == colon + 1 || *end != '\0' || parsed == 0 || parsed > 65535)
            return false;
        out->port = (uint16_t)parsed;
        *colon = '\0';
    }
    return out->host[0] != '\0' && out->path[0] == '/';
}

#define HTTPS_CA_FILE "/CA.CRT"
#define HTTPS_CA_MAX  4096
static char _https_ca_pem[HTTPS_CA_MAX + 1];

static int _http_get(const _http_url_t *url, char *response, size_t cap,
                     int timeout_ms) {
    if (!url->tls)
        return net_http_get(url->host, url->port, url->path,
                            response, cap, timeout_ms);
    if (!sys_rtc_is_set()) {
        sys_print("HTTPS: set the clock with date or sync time before connecting\n");
        return -1;
    }

    fat_file_t ca_file;
    if (fat_open(HTTPS_CA_FILE, &ca_file) != FAT_OK ||
        ca_file.size == 0 || ca_file.size > HTTPS_CA_MAX) {
        sys_print("HTTPS: install a PEM CA certificate at /CA.CRT\n");
        return -1;
    }
    int32_t ca_len = fat_read(&ca_file, _https_ca_pem, HTTPS_CA_MAX);
    if (ca_len < 0 || (uint32_t)ca_len != ca_file.size) {
        sys_print("HTTPS: could not read /CA.CRT\n");
        return -1;
    }
    _https_ca_pem[ca_len] = '\0';
    int n = net_https_get(url->host, url->port, url->path,
                          _https_ca_pem, (size_t)ca_len, response, cap,
                          timeout_ms);
    if (n < 0) sys_print("HTTPS: TLS connection or certificate validation failed\n");
    return n;
}

/* Opt-in foreground diagnostic exchange. No command history receives the
 * pairing token; only the exact allowlisted numeric reports leave the device. */
typedef struct {
    uint32_t start;
    bool stopped;
} rcon_local_t;

static int rcon_key(void) {
    int ch = getchar_timeout_us(0);
    return ch >= 0 ? ch : kbd_getc();
}

static bool rcon_cancel(void *ctx) {
    rcon_local_t *local = ctx;
    if (local->stopped || (uint32_t)(sys_time_ms() - local->start) >= RCON_SESSION_MS)
        return true;
    int ch = rcon_key();
    if (ch == 27 || ch == 3) local->stopped = true;
    return local->stopped;
}

static int rcon_wait_key(uint32_t start, uint32_t limit) {
    while ((uint32_t)(sys_time_ms() - start) < limit) {
        watchdog_update();
        int ch = rcon_key();
        if (ch >= 0) return ch;
        sleep_ms(10);
    }
    return -1;
}

static bool rcon_read_token(char token[RCON_TOKEN_LEN + 1u]) {
    uint32_t start = sys_time_ms();
    size_t len = 0;
    bool invalid = false;
    sys_print("Pairing token (32 lowercase hex, masked; Enter, Esc cancels): ");
    for (;;) {
        int ch = rcon_wait_key(start, 90000u);
        if (ch < 0 || ch == 27 || ch == 3) return false;
        if (ch == '\r' || ch == '\n') {
            sys_putchar('\n');
            token[len] = 0;
            return !invalid && rcon_token_valid(token);
        }
        if (ch == 8 || ch == 127) {
            if (len) {
                token[--len] = 0;
                sys_print("\b \b");
            }
        } else if (ch < 128 && rcon_hex((char)ch) && len < RCON_TOKEN_LEN) {
            token[len++] = (char)ch;
            sys_putchar('*');
        } else invalid = true;
    }
}

static bool rcon_report(char *report, size_t cap, unsigned seq, rcon_operation_t op) {
    int n = -1;
    if (op == RCON_INFO) {
        runtime_metrics_t m;
        metrics_snapshot(&m);
        n = snprintf(report, cap, "HBRC/1 %u INFO %s %lu %lu %lu %lu\n", seq,
                     PICOOS_VERSION, (unsigned long)(sys_time_ms() / 1000u),
                     (unsigned long)m.heap_free_bytes, (unsigned long)m.sys_open_handles,
                     (unsigned long)m.mapp_open_handles);
    } else if (op == RCON_POWER) {
        int pct = kbd_battery_percent();
        n = snprintf(report, cap, "HBRC/1 %u POWER %d %u %lu %s\n", seq, pct,
                     kbd_is_charging() ? 1u : 0u,
                     (unsigned long)(clock_get_hz(clk_sys) / 1000000u),
                     power_profile_name(app_power_profile()));
    } else if (op == RCON_JOBS) {
        unsigned counts[TASK_CANCELLED + 1u] = {0};
        task_queue_t *q = task_system_queue();
        for (unsigned i = 0; i < TASK_CAPACITY; ++i) {
            unsigned state = (unsigned)q->slots[i].state;
            if (state <= TASK_CANCELLED) ++counts[state];
        }
        n = snprintf(report, cap, "HBRC/1 %u JOBS %u %u %u %u %u %u\n", seq,
                     counts[TASK_WAITING], counts[TASK_RUNNING], counts[TASK_PAUSED],
                     counts[TASK_DONE], counts[TASK_FAILED], counts[TASK_CANCELLED]);
    }
    return n > 0 && (size_t)n < cap;
}

bool net_app_rconsole(const char *arg) {
    rcon_endpoint_t ep;
    if (!rcon_endpoint(arg, &ep)) {
        sys_print("Usage: rconsole https://HOST[:PORT] (LAN only; /RCON.CRT)\n");
        return false;
    }
    if (sys_output_captured() || core1_is_running() || net_time_busy() ||
        !net_is_connected() || !sys_rtc_is_set()) {
        sys_print("Remote Console: needs local console, WiFi, RTC and idle network worker.\n");
        return false;
    }
    fat_file_t ca;
    if (fat_open("/RCON.CRT", &ca) != FAT_OK || !ca.size || ca.size > HTTPS_CA_MAX) {
        sys_print("Remote Console: install the explicit trusted CA at /RCON.CRT.\n");
        return false;
    }
    int32_t len = fat_read(&ca, _https_ca_pem, HTTPS_CA_MAX);
    if (len <= 0 || (uint32_t)len != ca.size) {
        sys_print("Remote Console: CA read failed.\n");
        return false;
    }
    _https_ca_pem[len] = 0;
    char confirm[256];
    snprintf(confirm, sizeof confirm, "Remote Console: https://%s:%u\n"
             "Read-only diagnostics, 3 minutes max. Press Y (no Enter) to approve: ",
             ep.host, (unsigned)ep.port);
    sys_print(confirm);
    int key = rcon_wait_key(sys_time_ms(), 30000u);
    sys_putchar('\n');
    if (key != 'y' && key != 'Y') {
        sys_print("Remote Console: cancelled.\n");
        return false;
    }
    char token[RCON_TOKEN_LEN + 1u] = {0};
    char report[RCON_REPORT_MAX + 1u] = "HBRC/1 0 HELLO\n";
    char reply[RCON_FRAME_MAX + 1u] = {0};
    bool success = false;
    if (!rcon_read_token(token)) goto cleanup;
    sys_print("Remote Console: connecting with verified TLS; Esc stops.\n");
    rcon_local_t local = {.start = sys_time_ms()};
    net_rcon_request_t request = {.token = token, .report = report,
                                 .cancel = rcon_cancel, .ctx = &local};
    for (unsigned seq = 1; seq <= RCON_SESSION_MAX_REQUESTS; ++seq) {
        if (rcon_cancel(&local)) break;
        uint32_t elapsed = sys_time_ms() - local.start;
        if (elapsed >= RCON_SESSION_MS) break;
        uint32_t left = RCON_SESSION_MS - elapsed;
        int timeout = (int)(left < RCON_EXCHANGE_MS ? left : RCON_EXCHANGE_MS);
        int got = net_rcon_exchange(ep.host, ep.port, _https_ca_pem, (size_t)len,
                                    &request, reply, sizeof reply, timeout);
        rcon_operation_t op;
        if (got < 0 || rcon_cancel(&local) || !rcon_parse(reply, (size_t)got, seq, &op))
            break;
        if (op == RCON_STOP) {
            success = true;
            break;
        }
        if (!rcon_report(report, sizeof report, seq, op)) break;
    }
cleanup:
    mbedtls_platform_zeroize(token, sizeof token);
    mbedtls_platform_zeroize(report, sizeof report);
    mbedtls_platform_zeroize(reply, sizeof reply);
    /* Discard any already-buffered local input from the masked prompt,
       rather than let it spill into the shell command history. */
    for (unsigned i = 0; i < 128u; ++i)
        if (getchar_timeout_us(0) < 0) break;
    kbd_suppress_held();
    sys_print(success ? "Remote Console: session completed.\n" :
                        "Remote Console: stopped or refused; no automatic retry.\n");
    return success;
}

/* One bounded RAM-only response, shared with the explicit web reader. */
static char web_response[8192];

void net_app_fetch(const char *arg) {
    if (!arg || !*arg) {
        sys_print("Usage: fetch <url>\n");
        sys_print("  e.g. fetch http://example.com/\n");
        sys_print("  e.g. fetch https://example.com/ (requires /CA.CRT)\n");
        return;
    }
    if (!net_is_connected()) {
        sys_print("fetch: not connected to WiFi\n");
        return;
    }

    _http_url_t url;
    if (!_http_parse_url(arg, &url)) {
        sys_print("fetch: invalid URL; use http:// or https:// host/path\n");
        return;
    }

    char line[160];
    snprintf(line, sizeof line, "GET %.60s:%u%.80s ...", url.host,
             (unsigned)url.port, url.path);
    sys_print(line);
    sys_putchar('\n');

    char *response = web_response;
    int n = _http_get(&url, response, sizeof web_response, 15000);
    if (n < 0) {
        sys_print("fetch: request failed\n");
        return;
    }

    /* Display response body */
    for (int i = 0; i < n; i++) {
        char c = response[i];
        if (c == '\n' || (c >= ' ' && c < 127) || c == '\t')
            sys_putchar(c);
    }
    sys_putchar('\n');

    snprintf(line, sizeof line, "(%d bytes received)", n);
    sys_print(line);
    sys_putchar('\n');
}


/* Deliberately limited reader: no HTML rendering, scripts, redirects,
 * external entities, cookies, credentials, or automatic network traffic. */
static bool web_url(const char *arg, _http_url_t *url) {
    if (strncmp(arg, "https://", 8) != 0 || strchr(arg, '@') ||
        strchr(arg, '?') || strchr(arg, '#')) return false;
    for (const char *p = arg; *p; ++p)
        if ((unsigned char)*p <= 32 || (unsigned char)*p >= 127) return false;
    const char *path = strchr(arg + 8, '/');
    if (path && strlen(path) >= sizeof url->path) return false;
    if (!_http_parse_url(arg, url) || !url->tls || url->port != 443) return false;
    for (const char *p = url->host; *p; ++p)
        if (!(isalnum((unsigned char)*p) || *p == '.' || *p == '-')) return false;
    return true;
}

static void web_print_text(const char *start, const char *end, bool title) {
    unsigned printed = 0;
    for (const char *p = start; p < end && (!title || printed < 120); ++p) {
        unsigned char ch = (unsigned char)*p;
        if (title && ch == '&') {
            static const char *const entities[] = {"&amp;", "&lt;", "&gt;", "&quot;", "&apos;"};
            static const char decoded[] = "&<>\"'";
            for (unsigned i = 0; i < sizeof entities / sizeof entities[0]; ++i) {
                size_t len = strlen(entities[i]);
                if ((size_t)(end-p) >= len && memcmp(p, entities[i], len) == 0) {
                    ch = (unsigned char)decoded[i];
                    p += len - 1;
                    break;
                }
            }
        }
        if (ch == '\n' || ch == '\r' || ch == '\t') {
            if (title) ch = ' ';
            else if (ch == '\r') continue;
        } else if (ch < 32 || ch >= 127) ch = '?';
        sys_putchar((char)ch);
        ++printed;
    }
}

static unsigned web_titles(const char *body, bool atom) {
    const char *entry = atom ? "<entry>" : "<item>";
    const char *close = atom ? "</entry>" : "</item>";
    const char *p = body;
    unsigned count = 0;
    for (; count < 16 && (p = strstr(p, entry)) != NULL;) {
        const char *end = strstr(p, close);
        if (!end) break;
        const char *title = strstr(p, "<title>");
        if (title && title < end) {
            title += 7;
            const char *last = strstr(title, "</title>");
            if (last && last <= end) {
                sys_print("* ");
                web_print_text(title, last, true);
                sys_putchar('\n');
                ++count;
            }
        }
        p = end + strlen(close);
    }
    return count;
}

void net_app_web(const char *arg) {
    bool feed = arg && strncmp(arg, "feed ", 5) == 0;
    bool plain = arg && strncmp(arg, "text ", 5) == 0;
    _http_url_t url;
    if ((!plain && !feed) || !web_url(arg+5, &url)) {
        sys_print("Satchel Web: web text|feed https://HOST/PATH\n"
                  "HTTPS only; set clock and install /CA.CRT. 8 KiB limit.\n");
        return;
    }
    if (!net_is_connected()) {
        sys_print("web: connect WiFi first\n"); return;
    }
    int n = _http_get(&url, web_response, sizeof web_response, 20000);
    if (n < 0) {
        sys_print("web: verified request failed or exceeds 8191 bytes\n"); return;
    }
    if (memchr(web_response, 0, (size_t)n) != NULL) {
        sys_print("web: binary response rejected\n"); return;
    }
    if (plain) {
        web_print_text(web_response, web_response+n, false);
        sys_putchar('\n');
    } else {
        if (strstr(web_response, "<!DOCTYPE") || strstr(web_response, "<!ENTITY")) {
            sys_print("web: DTD/entities unsupported\n"); return;
        }
        bool atom = strstr(web_response, "<feed") != NULL;
        if (!atom && !strstr(web_response, "<rss")) {
            sys_print("web: expected RSS or Atom feed\n"); return;
        }
        if (!web_titles(web_response, atom))
            sys_print("web: no supported item titles found\n");
    }
    memset(web_response, 0, (size_t)n);
}

/* Link state is RAM-only, bounded and replaced on every actual page request.
   The shared response buffer is never kept alive by a link. */
static navigator_links_t _navigator_links;

typedef enum { NAV_PLAIN, NAV_GEMTEXT, NAV_GOPHER } navigator_page_t;

static void navigator_number(unsigned number) {
    char text[16];
    snprintf(text, sizeof text, "[%u] ", number);
    ui_print(UI_ACCENT, text);
}

static void navigator_show_page(const char *start, const char *end, navigator_page_t kind,
                                const char *base) {
    bool preformatted = false;
    for (const char *p = start; p < end;) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *last = nl ? nl : end;
        if (last > p && last[-1] == '\r') --last;
        size_t len = (size_t)(last - p);
        int number = 0;
        if (kind == NAV_GEMTEXT) {
            if (len >= 3 && !memcmp(p, "```", 3)) preformatted = !preformatted;
            else if (!preformatted)
                number = navigator_link_gemtext(&_navigator_links, base, p, len);
        } else if (kind == NAV_GOPHER)
            number = navigator_link_gopher(&_navigator_links, p, len);
        else number = navigator_link_plain(&_navigator_links, p, len);
        if (number) navigator_number((unsigned)number);
        web_print_text(p, last, false);
        sys_putchar('\n');
        p = nl ? nl + 1 : end;
    }
}

static void navigator_list_links(void) {
    if (!_navigator_links.count) {
        sys_print("Navigator: no selectable links on this page\n");
        return;
    }
    for (unsigned i = 0; i < _navigator_links.count; ++i) {
        const navigator_link_t *link = &_navigator_links.entries[i];
        navigator_number(i + 1);
        sys_print(link->label);
        sys_print("\n    ");
        sys_print(link->target);
        sys_putchar('\n');
    }
}

static bool navigator_is_gemtext(const char *meta, size_t len) {
    const char type[] = "text/gemini";
    if (len < sizeof type - 1) return false;
    for (size_t i = 0; i < sizeof type - 1; ++i)
        if (tolower((unsigned char)meta[i]) != type[i]) return false;
    return true; /* The complete supported media type was validated already. */
}

static void navigator_https(const char *arg) {
    _http_url_t url;
    if (!navigator_link_https(arg) || !web_url(arg, &url)) {
        sys_print("Navigator: invalid HTTPS URL; no request sent\n");
        return;
    }
    if (!net_is_connected()) {sys_print("web: connect WiFi first\n");return;}
    int n = _http_get(&url, web_response, sizeof web_response, 20000);
    if (n < 0) sys_print("web: verified request failed or exceeds 8191 bytes\n");
    else if (memchr(web_response, 0, (size_t)n))
        sys_print("web: binary response rejected\n");
    else navigator_show_page(web_response, web_response + n, NAV_PLAIN, NULL);
    memset(web_response, 0, sizeof web_response);
}

/* Gemini reuses the existing CA buffer and TLS transport. A separate
 * explicitly installed trust anchor permits private/self-signed capsules
 * without changing HTTPS trust or accepting a certificate automatically. */
static void navigator_gemini(const char *arg) {
    navigator_gemini_t url;
    if (!navigator_gemini_parse(arg, &url)) {
        sys_print("Gemini: invalid or overlong URL; no request sent\n");
        return;
    }
    if (!net_is_connected()) {sys_print("Gemini: connect WiFi first\n");return;}
    if (!sys_rtc_is_set()) {
        sys_print("Gemini: set the clock with date or ntp first\n");
        return;
    }
    fat_file_t file;
    fat_result_t status = fat_open("/GEMINI.CRT", &file);
    const char *anchor = "/GEMINI.CRT";
    if (status == FAT_ERR_NOTFOUND) {
        anchor = HTTPS_CA_FILE;
        status = fat_open(anchor, &file);
    }
    if (status != FAT_OK || !file.size || file.size > HTTPS_CA_MAX) {
        sys_print("Gemini: install a trusted PEM CA at /GEMINI.CRT or /CA.CRT\n");
        return;
    }
    int32_t len = fat_read(&file, _https_ca_pem, HTTPS_CA_MAX);
    if (len <= 0 || (uint32_t)len != file.size) {
        sys_print("Gemini: could not read trust anchor\n");
        return;
    }
    _https_ca_pem[len] = 0;
    sys_print("Gemini: certificate verification with ");
    sys_print(anchor);
    sys_putchar('\n');
    int n = net_gemini_get(url.host, url.port, url.uri,
                           _https_ca_pem, (size_t)len, web_response,
                           sizeof web_response, 20000);
    navigator_gemini_reply_t reply;
    if (n < 0) {
        sys_print("Gemini: verified request failed, incomplete TLS close or 8 KiB limit\n");
    } else if (!navigator_gemini_reply(web_response, (size_t)n, &reply)) {
        sys_print("Gemini: invalid response header\n");
    } else {
        char line[32];
        snprintf(line, sizeof line, "Gemini status %02u: ", reply.status);
        sys_print(line);
        const char *meta = web_response + reply.meta_at;
        web_print_text(meta, meta + reply.meta_len, true);
        sys_putchar('\n');
        const char *body = web_response + reply.body_at;
        size_t body_len = (size_t)n - reply.body_at;
        if (reply.status / 10 == 2) {
            if (!navigator_gemini_text_type(meta, reply.meta_len))
                sys_print("Gemini: unsupported media type; text only\n");
            else if (memchr(body, 0, body_len))
                sys_print("Gemini: binary response rejected\n");
            else {
                if (body_len >= 3 && !memcmp(body, "\xef\xbb\xbf", 3)) body += 3;
                navigator_show_page(body, web_response + n,
                    navigator_is_gemtext(meta, reply.meta_len) ? NAV_GEMTEXT : NAV_PLAIN, url.uri);
            }
        } else if (reply.status == 11) {
            sys_print("Gemini: sensitive input unsupported; nothing sent\n");
        } else if (reply.status / 10 == 1) {
            sys_print("Gemini: input requested; enter an encoded query manually\n");
        } else if (reply.status / 10 == 3) {
            sys_print("Gemini: redirect not followed; choose destination explicitly\n");
            char dest[NAVIGATOR_GEMINI_URI_MAX];
            if (navigator_link_resolve(url.uri, meta, reply.meta_len, dest))
                (void)navigator_link_add(&_navigator_links, dest, "Redirect destination", 20);
        } else if (reply.status / 10 == 6) {
            sys_print("Gemini: client certificates unsupported\n");
        }
    }
    memset(web_response, 0, sizeof web_response);
}

/* Gopher text/menu transport; parsing never dispatches any child link. */
static void navigator_gopher(const char *arg) {
    navigator_gopher_t url;
    if (!navigator_gopher_parse(arg, &url)) {
        sys_print("Navigator: invalid Gopher URL; no request sent\n");
        return;
    }
    if (!net_is_connected()) {sys_print("navigator: connect WiFi first\n");return;}
    sys_print("Gopher: unencrypted connection; no credentials.\n");
    uint32_t ip;
    if (net_dns_resolve(url.host, &ip, 5000) != 0) {
        sys_print("navigator: DNS failed\n");return;
    }
    net_tcp_t *conn = net_tcp_connect(ip, url.port, 5000);
    if (!conn) {sys_print("navigator: connection failed\n");return;}
    char request[sizeof url.selector + 2];
    int len = snprintf(request, sizeof request, "%s\r\n", url.selector);
    int end = -1;
    size_t used = 0;
    if (len > 0 && (size_t)len < sizeof request &&
        net_tcp_send(conn, request, (size_t)len) == len) {
        absolute_time_t deadline = make_timeout_time_ms(15000);
        while (used < sizeof web_response - 1 &&
               absolute_time_diff_us(get_absolute_time(), deadline) > 0) {
            int n = net_tcp_recv_status(conn, web_response + used,
                                        sizeof web_response - 1 - used, 500);
            if (n == -2) continue;
            if (n <= 0) break;
            used += (size_t)n;
            end = navigator_gopher_end(web_response, used);
            if (end >= 0) break;
            watchdog_update();
        }
    }
    net_tcp_close(conn);
    if (end < 0) sys_print("navigator: incomplete/invalid Gopher reply or 8 KiB limit\n");
    else {
        if (url.type == '1') sys_print("Gopher menu (type, label, selector, host, port):\n");
        navigator_show_page(web_response, web_response + end,
                            url.type == '1' ? NAV_GOPHER : NAV_PLAIN, NULL);
    }
    memset(web_response, 0, used);
}

/* Explicit page navigation. Copy a selected destination before clearing the
   old page: a failed request must not leave stale selectable links. */
static void navigator_open(const char *arg) {
    memset(&_navigator_links, 0, sizeof _navigator_links);
    if (!strncmp(arg, "gemini://", 9)) navigator_gemini(arg);
    else if (!strncmp(arg, "https://", 8)) navigator_https(arg);
    else if (!strncmp(arg, "gopher://", 9)) navigator_gopher(arg);
    else sys_print("Navigator: unsupported URL; no request sent\n");
    if (_navigator_links.count)
        sys_print("Navigator: navigator links (select) or navigator N; navigator list (targets)\n");
}

void net_app_navigator(const char *arg) {
    if (!arg || !*arg) {
        sys_print("Satchel Navigator: navigator https://HOST/PATH\n"
                  "  navigator gopher://HOST[:PORT]/[0|1]SELECTOR\n"
                  "  navigator gemini://HOST[:PORT]/PATH\n"
                  "  navigator links | navigator list | navigator N\n"
                  "HTTPS/Gemini verified; Gopher unencrypted. Text only.\n"
                  "Gemini trust: /GEMINI.CRT or /CA.CRT. No automatic links.\n");
        return;
    }
    if (!strcmp(arg, "list")) {
        navigator_list_links();
        return;
    }
    int number = navigator_link_number(arg);
    bool menu = !strcmp(arg, "links");
    if (menu) {
        navigator_list_links();
        if (!_navigator_links.count) return;
        const char *items[NAVIGATOR_LINK_MAX];
        for (unsigned i = 0; i < _navigator_links.count; ++i)
            items[i] = _navigator_links.entries[i].label;
        sys_print("Navigator: choose with Up/Down, Enter; Esc cancels\n");
        int choice = ui_menu("Navigator links", "Select", items, (int)_navigator_links.count, 0);
        if (choice < 0) {sys_print("Navigator: cancelled; no request sent\n");return;}
        number = choice + 1;
    }
    if (menu || number || (*arg >= '0' && *arg <= '9')) {
        if (number < 1 || (unsigned)number > _navigator_links.count) {
            sys_print("Navigator: link number unavailable; no request sent\n");
            return;
        }
        char dest[NAVIGATOR_GEMINI_URI_MAX];
        const char *target = _navigator_links.entries[number - 1].target;
        memcpy(dest, target, strlen(target) + 1);
        sys_print("Navigator: open ");
        sys_print(dest);
        sys_putchar('\n');
        if (menu) {
            sys_print("Y opens this destination; any other key cancels.\n");
            int key = sys_getchar();
            if (key != 'y' && key != 'Y') {
                sys_print("Navigator: cancelled; no request sent\n");
                return;
            }
        }
        navigator_open(dest);
    } else navigator_open(arg);
}

/* HB Link uses explicit private IPv4 rooms and no persistent config. */
static bool hb_room(const char *base, _http_url_t *url) {
    unsigned a,b,c,d,port;
    int at=0;
    if (sscanf(base,"%u.%u.%u.%u:%u/h/%n",&a,&b,&c,&d,&port,&at)!=5 ||
        at<=0 || a>255 || b>255 || c>255 || d>255 || !port || port>65535 ||
        !(a==10 || (a==172 && b>=16 && b<=31) || (a==192 && b==168)) ||
        strlen(base+at)!=16) return false;
    for (const char *p=base+at;*p;++p)
        if (!((*p>='0'&&*p<='9')||(*p>='a'&&*p<='f'))) return false;
    /* lwIP accepts octal and other noncanonical spellings. Reject them
     * before forwarding the URL, so the private-address check and connection
     * refer to exactly the same IPv4 address. */
    char prefix[32];
    int n=snprintf(prefix,sizeof prefix,"%u.%u.%u.%u:%u/h/",a,b,c,d,port);
    if (n!=at || n<0 || (size_t)n>=sizeof prefix || memcmp(base,prefix,(size_t)n))
        return false;
    char full[112];
    n=snprintf(full,sizeof full,"http://%s",base);
    return n>0 && (size_t)n<sizeof full && _http_parse_url(full,url);
}
static bool hb_path(const char *path) {
    if (!*path) return false;
    for (const char *p=path;*p;++p) {
        char ch=*p;
        if (!((ch>='a'&&ch<='z')||(ch>='A'&&ch<='Z')||
              (ch>='0'&&ch<='9')||ch=='/'||ch=='%'||ch=='.'||ch=='_'||ch=='-'||ch=='~')) return false;
    }
    return true;
}
static bool hb_peer(const char *peer) {
    return !strcmp(peer,"mac") || !strcmp(peer,"gizmo");
}
static bool hb_filename(const char *name) {
    size_t n=strlen(name);
    if (!n || n>12 || !isalnum((unsigned char)name[0])) return false;
    unsigned stem=0,ext=0;bool dot=false;
    for (const char *p=name;*p;++p) {
        if (*p=='.' && !dot) {dot=true;continue;}
        if (!(isalnum((unsigned char)*p)||*p=='_'||*p=='-')) return false;
        if(dot) ++ext;else ++stem;
    }
    return stem>0 && stem<=8 && ext<=3 && (!dot||ext>0);
}
static int hb_request(const _http_url_t *room,const char *path,char *buf,size_t cap) {
    _http_url_t url=*room;
    int n=snprintf(url.path,sizeof url.path,"%s/%s",room->path,path);
    if(n<0 || (size_t)n>=sizeof url.path)return -1;
    return _http_get(&url,buf,cap,15000);
}
static void hb_digest(const void *buf,size_t len,uint8_t digest[32]) {
    sha256_ctx_t ctx;
    sha256_init(&ctx);sha256_update(&ctx,buf,len);sha256_final(&ctx,digest);
}
#define HB_FILE_MAX 4096
/* HTTP helper buffers headers as well as body before removing headers. */
static uint8_t hb_file_data[HB_FILE_MAX+512];
/* v2 uses a bounded, complete HTTP exchange. Legacy endpoints are unchanged. */
static bool hb_send_wait(net_tcp_t *conn,const void *data,size_t len,absolute_time_t deadline) {
    while (absolute_time_diff_us(get_absolute_time(),deadline)>0) {
        if (net_tcp_send(conn,data,len)==(int)len) return true;
        watchdog_update();
        sleep_ms(10);
    }
    return false;
}
static int hb_http_v2(const _http_url_t *room,const char *path,const uint8_t *upload,
                      size_t upload_len,char *response,size_t cap) {
    uint32_t ip;
    if (cap<2 || net_dns_resolve(room->host,&ip,5000)<0) return -1;
    char request[512];
    int n;
    if (upload)
        n=snprintf(request,sizeof request,"POST %s/%s HTTP/1.0\r\nHost: %s\r\n"
                   "Content-Length: %lu\r\nConnection: close\r\n\r\n",room->path,path,
                   room->host,(unsigned long)upload_len);
    else
        n=snprintf(request,sizeof request,"GET %s/%s HTTP/1.0\r\nHost: %s\r\n"
                   "Connection: close\r\n\r\n",room->path,path,room->host);
    if (n<0 || (size_t)n>=sizeof request) return -1;
    net_tcp_t *conn=net_tcp_connect(ip,room->port,10000);
    if (!conn) return -1;
    int result=-1;
    absolute_time_t deadline=make_timeout_time_ms(30000);
    if (!hb_send_wait(conn,request,(size_t)n,deadline)) goto close;
    for (size_t sent=0;sent<upload_len;) {
        size_t chunk=upload_len-sent;
        if (chunk>1024) chunk=1024;
        if (!hb_send_wait(conn,upload+sent,chunk,deadline)) goto close;
        sent+=chunk;
    }
    size_t got=0;
    while (got<cap-1 && absolute_time_diff_us(get_absolute_time(),deadline)>0) {
        n=net_tcp_recv_status(conn,response+got,cap-1-got,5000);
        if (n==-2) continue;
        if (n<0) break;
        if (!n) {
            size_t offset,length;
            response[got]='\0';
            if (hb_sync_http_body(response,got,&offset,&length)) {
                memmove(response,response+offset,length+1);
                result=(int)length;
            }
            break;
        }
        got+=(size_t)n;
    }
close:
    net_tcp_close(conn);
    return result;
}
static bool hb_catalog_remote(const char *base,hb_catalog_t *catalog) {
    _http_url_t room;
    if (!hb_room(base,&room) || !net_is_connected()) return false;
    char *wire=malloc(HB_CATALOG_WIRE_CAP);
    if (!wire) return false;
    int got=hb_http_v2(&room,"catalog/v2",NULL,0,wire,HB_CATALOG_WIRE_CAP);
    bool ok=got>0 && hb_catalog_parse_version(wire,(size_t)got,catalog,2);
    free(wire);
    if (ok) return true;
    /* Old read-only servers still work, but cannot be used for sync. */
    got=hb_request(&room,"catalog/v1",(char *)hb_file_data,sizeof hb_file_data);
    return got>0 && (size_t)got<sizeof hb_file_data-1 &&
           hb_catalog_parse((const char *)hb_file_data,(size_t)got,catalog);
}
void net_app_hbcat(const char *arg) {
    char base[96],extra;
    if (!arg || sscanf(arg,"%95s %c",base,&extra)!=1) {
        sys_print("hbcat HOST:PORT/h/ROOM\n");return;
    }
    hb_catalog_t *catalog=calloc(1,sizeof *catalog);
    if (!catalog) {sys_print("hbcat: out of memory\n");return;}
    if (!hb_catalog_remote(base,catalog)) {
        sys_print("hbcat: invalid/unavailable catalog\n");
    } else {
        ui_printf(UI_ACCENT,"HB Link v%u: %u files\n",catalog->version,catalog->count);
        for (unsigned i=0;i<catalog->count;++i)
            ui_printf(UI_TEXT,"%-12s %lu bytes\n",catalog->entries[i].name,
                      (unsigned long)catalog->entries[i].size);
    }
    free(catalog);
}
typedef struct {
    hb_catalog_t catalog;
    bool invalid;
} hb_local_catalog_t;
static void hb_catalog_collect(const char *short_name,const char *long_name,
                               uint32_t size,bool is_dir,void *ctx) {
    if (is_dir) return;
    hb_local_catalog_t *local=ctx;
    char name[13],long_canonical[13];
    if (local->invalid || !hb_catalog_name(short_name,name) ||
        (long_name && (!hb_catalog_name(long_name,long_canonical) || strcmp(name,long_canonical)!=0)) ||
        size>HB_CATALOG_FILE_MAX || local->catalog.count==HB_CATALOG_MAX ||
        hb_catalog_find(&local->catalog,name)>=0) {
        local->invalid=true;return;
    }
    hb_catalog_entry_t *entry=&local->catalog.entries[local->catalog.count++];
    memcpy(entry->name,name,strlen(name)+1);entry->size=size;
}
static bool hb_local_path(const char *dir,const char *name,char *path,size_t cap) {
    if (!*dir || *dir!='/') return false;
    int n=snprintf(path,cap,"%s%s%s",dir,dir[strlen(dir)-1]=='/'?"":"/",name);
    return n>0 && (size_t)n<cap;
}
static bool hb_local_hash(const char *path,uint32_t expected,uint8_t digest[32]) {
    fat_file_t file;
    if (fat_open(path,&file)!=FAT_OK || file.size!=expected) return false;
    sha256_ctx_t hash;
    sha256_init(&hash);
    uint32_t left=file.size;
    while (left) {
        uint32_t chunk=left>HB_FILE_MAX?HB_FILE_MAX:left;
        if (fat_read(&file,hb_file_data,chunk)!=(int32_t)chunk) return false;
        sha256_update(&hash,hb_file_data,chunk);
        left-=chunk;
        watchdog_update();
    }
    sha256_final(&hash,digest);
    return true;
}
static bool hb_catalog_local(const char *dir,hb_local_catalog_t *local) {
    if (*dir!='/' || fat_ls_ex(dir,hb_catalog_collect,local)!=FAT_OK || local->invalid)
        return false;
    for (unsigned i=0;i<local->catalog.count;++i) {
        hb_catalog_entry_t *entry=&local->catalog.entries[i];
        char path[112];
        if (!hb_local_path(dir,entry->name,path,sizeof path) ||
            !hb_local_hash(path,entry->size,entry->digest)) return false;
    }
    return true;
}
static bool hb_sync_file(const _http_url_t *room,const char *dir,
                        const hb_catalog_entry_t *entry,bool pull,uint8_t *data,size_t cap) {
    char path[112],suffix[104],hex[SHA256_HEX_SIZE],ack[512];
    sha256_hex(entry->digest,hex);
    int n=snprintf(suffix,sizeof suffix,"sync/v2/file/%s/%s",entry->name,hex);
    if (n<0 || (size_t)n>=sizeof suffix || !hb_local_path(dir,entry->name,path,sizeof path)
        || entry->size>HB_CATALOG_FILE_MAX) return false;
    uint8_t digest[32];
    fat_file_t file;
    if (pull) {
        int got=hb_http_v2(room,suffix,NULL,0,(char *)data,cap);
        if (got<0 || (uint32_t)got!=entry->size) return false;
        hb_digest(data,entry->size,digest);
        if (memcmp(digest,entry->digest,sizeof digest)!=0) return false;
        /* No disk writes before length and digest both agree; exclusive create
           rejects files or directories that appeared after the preview. */
        if (fat_create(path,data,entry->size)!=FAT_OK) return false;
        return hb_local_hash(path,entry->size,digest) &&
               memcmp(digest,entry->digest,sizeof digest)==0;
    }
    if (fat_open(path,&file)!=FAT_OK || file.size!=entry->size ||
        (file.size && fat_read(&file,data,file.size)!=(int32_t)file.size)) return false;
    hb_digest(data,entry->size,digest);
    if (memcmp(digest,entry->digest,sizeof digest)!=0) return false;
    int got=hb_http_v2(room,suffix,data,entry->size,ack,sizeof ack);
    char expected[72];
    n=snprintf(expected,sizeof expected,"OK %s\n",hex);
    return n>0 && got==n && memcmp(ack,expected,(size_t)n)==0;
}
typedef struct {
    hb_local_catalog_t local;
    hb_catalog_t remote;
    char rows[HB_CATALOG_MAX*2][40];
} hb_preview_t;
void net_app_commander2(const char *arg) {
    char base[96],dir[96],extra;
    if (!arg || sscanf(arg,"%95s %95s %c",base,dir,&extra)!=2 || *dir!='/') {
        sys_print("commander2 HOST:PORT/h/ROOM /DIR\n"
                  "Flat folder: up to 64 files of 32 KiB. Sync missing only.\n");return;
    }
    hb_preview_t *preview=calloc(1,sizeof *preview);
    if (!preview) {sys_print("Commander II: out of memory\n");return;}
    _http_url_t room;
    uint32_t identity;
    if (!hb_room(base,&room) || !hb_catalog_remote(base,&preview->remote)) {
        sys_print("Commander II: invalid/unavailable catalog\n");goto done;
    }
    if (fat_dir_identity(dir,&identity)!=FAT_OK || !hb_catalog_local(dir,&preview->local)) {
        sys_print("Commander II: local listing/read failed or unsupported file.\n"
                  "Use a flat folder of at most 64 canonical 8.3 files, <=32 KiB each.\n");goto done;
    }
    uint32_t generation=fat_generation();
    hb_catalog_t *local=&preview->local.catalog,*remote=&preview->remote;
    hb_sync_plan_t plan=hb_catalog_plan(local,remote);
    unsigned rows=0;
    for (unsigned i=0;i<local->count;++i) {
        const hb_catalog_entry_t *entry=&local->entries[i];
        int j=hb_catalog_find(remote,entry->name);
        const char *status=j<0?"LOCAL":hb_catalog_same(entry,&remote->entries[j])?"SAME":"CONFLICT";
        snprintf(preview->rows[rows],sizeof preview->rows[rows],"%-12s %-12s %s",
                 entry->name,j<0?"-":remote->entries[j].name,status);
        ++rows;
    }
    for (unsigned i=0;i<remote->count;++i) {
        const char *name=remote->entries[i].name;
        if (hb_catalog_find(local,name)>=0) continue;
        snprintf(preview->rows[rows],sizeof preview->rows[rows],"%-12s %-12s REMOTE","-",name);
        ++rows;
    }
    bool pull=false,push=false;
    if (rows) {
        const unsigned visible=LCD_ROWS-3;
        unsigned first=0;
        ui_set_fullscreen(true);
        ui_header("Commander II",remote->version==2?"Sync preview":"Preview only");
        ui_row(1,"LOCAL        REMOTE       STATUS",UI_MUTED);
        ui_footer(remote->version==2?"P Pull U Push S Both  Esc exit":"Up/Down scroll  Enter/Esc exit");
        for (;;) {
            for (unsigned i=0;i<visible;++i)
                ui_row((int)i+2,first+i<rows?preview->rows[first+i]:"",UI_TEXT);
            int ch=sys_getchar();
            if (ch=='q'||ch=='Q'||ch==0x1b||ch==0x18||ch==0x03||ch=='\r'||ch=='\n') break;
            if (remote->version==2) {
                if (ch=='p'||ch=='P') {pull=true;break;}
                if (ch=='u'||ch=='U') {push=true;break;}
                if (ch=='s'||ch=='S') {pull=push=true;break;}
            }
            if ((ch=='k'||ch=='w'||ch==0x10||ch==0xb5) && first>0) --first;
            if ((ch=='j'||ch==0x0e||ch==0xb4) && first+visible<rows) ++first;
        }
        ui_set_fullscreen(false);
    } else sys_print("Commander II: both catalogs empty\n");
    if (!pull && !push) {
        sys_print("Preview complete; no files changed.\n");goto done;
    }
    if ((pull && local->count+plan.pull>HB_CATALOG_MAX) ||
        (push && remote->count+plan.push>HB_CATALOG_MAX)) {
        sys_print("Sync would exceed 64 entries on a destination; no files changed.\n");goto done;
    }
    unsigned total=(pull?plan.pull:0)+(push?plan.push:0);
    ui_printf(UI_ACCENT,"Pull %u, push %u, skip %u conflicts.\n",
              pull?plan.pull:0,push?plan.push:0,plan.conflicts);
    if (!total) {sys_print("No missing files to sync.\n");goto done;}
    sys_print("Create missing files only? Y confirms; any other key cancels.\n");
    int ch=sys_getchar();
    if (ch!='y' && ch!='Y') {sys_print("Cancelled; no files changed.\n");goto done;}
    /* Re-read both inventories after confirmation. If either changed, don't
       apply a stale plan. Compare counts and hashes independent of ordering. */
    hb_preview_t *fresh=calloc(1,sizeof *fresh);
    uint32_t current;
    bool unchanged=fresh && fat_generation()==generation &&
                   fat_dir_identity(dir,&current)==FAT_OK && current==identity &&
                   hb_catalog_local(dir,&fresh->local) && hb_catalog_remote(base,&fresh->remote)
                   && fresh->remote.version==2;
    if (unchanged) {
        hb_sync_plan_t a=hb_catalog_plan(local,&fresh->local.catalog);
        hb_sync_plan_t b=hb_catalog_plan(remote,&fresh->remote);
        unchanged=!(a.pull||a.push||a.conflicts||b.pull||b.push||b.conflicts);
    }
    free(fresh);
    if (!unchanged) {sys_print("Catalog changed/unavailable; refresh preview. No files changed.\n");goto done;}
    size_t cap=HB_CATALOG_FILE_MAX+1024;
    uint8_t *data=malloc(cap);
    if (!data) {sys_print("Sync: insufficient memory; no files changed.\n");goto done;}
    unsigned completed=0;
    kbd_suppress_held();
    sys_print("Esc stops after the current file; verified copies remain.\n");
    for (unsigned direction=0;direction<2;++direction) {
        bool downloading=direction==0;
        if ((downloading&&!pull)||(!downloading&&!push)) continue;
        hb_catalog_t *source=downloading?remote:local,*dest=downloading?local:remote;
        for (unsigned i=0;i<source->count;++i) {
            hb_catalog_entry_t *entry=&source->entries[i];
            if (hb_catalog_find(dest,entry->name)>=0) continue;
            int key=getchar_timeout_us(0);
            if (key==PICO_ERROR_TIMEOUT) key=kbd_getc();
            if (key==0x1b || key==0x03 || key=='q' || key=='Q') {
                ui_printf(UI_ACCENT,"Cancelled: %u/%u verified copies remain.\n",completed,total);
                free(data);goto done;
            }
            if (fat_generation()!=generation ||
                fat_dir_identity(dir,&current)!=FAT_OK || current!=identity ||
                !hb_sync_file(&room,dir,entry,downloading,data,cap)) {
                ui_printf(UI_ERROR,"Sync stopped at %s (%u/%u verified).\n",
                          entry->name,completed,total);
                sys_print("Check both folders; refresh preview before retrying.\n");
                free(data);goto done;
            }
            generation=fat_generation();
            ++completed;
            ui_printf(UI_SUCCESS,"%s %s verified (%u/%u)\n",
                      downloading?"Pulled":"Pushed",entry->name,completed,total);
            watchdog_update();
        }
    }
    free(data);
    ui_printf(UI_SUCCESS,"Sync complete: %u verified, %u conflicts untouched.\n",completed,plan.conflicts);
done:
    free(preview);
}
void net_app_hblink(const char *arg) {
    char base[96],path[97],extra;
    _http_url_t room;
    if (!arg || sscanf(arg,"%95s %96s %c",base,path,&extra)!=2 ||
        !hb_room(base,&room) || !hb_path(path)) {
        sys_print("hblink HOST:PORT/h/ROOM PATH\n"
                  "pico | pico/mac/TEXT | pico/gizmo/TEXT\n"
                  "a/ttt/pico/gizmo | a/nim | a/life | a/tally | a/note/pico\n"
                  "Trusted LAN; non-sensitive text only.\n");return;
    }
    char full[208];
    int n=snprintf(full,sizeof full,"http://%s/%s",base,path);
    if(n>0 && (size_t)n<sizeof full)net_app_fetch(full);
}
/* Only enumerate offers explicitly addressed to this Pico. */
void net_app_hbdir(const char *arg) {
    char base[96], peer[8], extra, path[40], reply[768];
    _http_url_t room;
    if (!arg || sscanf(arg,"%95s %7s %c",base,peer,&extra)!=2 ||
        !hb_room(base,&room) || !hb_peer(peer) || !net_is_connected()) {
        sys_print("hbdir HOST:PORT/h/ROOM mac|gizmo (connect first)\n");
        return;
    }
    snprintf(path,sizeof path,"f/status/%s/pico",peer);
    int got=hb_request(&room,path,reply,sizeof reply);
    if (got<5 || (size_t)got>=sizeof reply || memcmp(reply,"FILE ",5)) {
        sys_print("hbdir: no valid reply. Check WiFi and retry.\n");return;
    }
    for (int i=0;i<got;++i) {
        unsigned char c=(unsigned char)reply[i];
        if (c>=32 && c<127) sys_putchar((char)c);
    }
    sys_putchar('\n');
}
void net_app_hbget(const char *arg) {
    char base[96],peer[8],name[13],expected[65],extra,path[96],local[16];
    unsigned id,size;
    _http_url_t room;
    if(!arg || sscanf(arg,"%95s %7s %u %u %64s %12s %c",base,peer,&id,&size,expected,name,&extra)!=6 ||
       !hb_room(base,&room) || !hb_peer(peer) || !id || !size || size>HB_FILE_MAX ||
       !hb_filename(name) || strlen(expected)!=64 || !net_is_connected()) {
        sys_print("hbget HOST:PORT/h/ROOM FROM ID SIZE SHA256 NEWNAME\n");return;
    }
    uint8_t parsed[32],digest[32];
    if(!sha256_parse_hex(expected,parsed)){sys_print("hbget: invalid digest\n");return;}
    snprintf(local,sizeof local,"/%s",name);
    fat_file_t probe;
    if(fat_open(local,&probe)!=FAT_ERR_NOTFOUND ||
       fat_is_dir(local)==FAT_OK){sys_print("hbget: destination must be a new root file\n");return;}
    snprintf(path,sizeof path,"f/raw/%s/pico/%u",peer,id);
    int got=hb_request(&room,path,(char *)hb_file_data,sizeof hb_file_data);
    if(got<0 || (unsigned)got!=size){sys_print("hbget: size mismatch; no write\n");return;}
    hb_digest(hb_file_data,size,digest);
    if(!sha256_hex_equal(expected,digest)){sys_print("hbget: SHA256 mismatch; no write\n");return;}
    if(fat_create(local,hb_file_data,size)!=FAT_OK){sys_print("hbget: create failed\n");return;}
    /* Verify the newly created file against the explicit expected digest. */
    if(fat_open(local,&probe)!=FAT_OK || probe.size!=size ||
       fat_read(&probe,hb_file_data,size)!=(int32_t)size){
        sys_print("hbget: saved file readback failed; inspect destination\n");return;
    }
    hb_digest(hb_file_data,size,digest);
    if(!sha256_hex_equal(expected,digest)){
        sys_print("hbget: saved file digest mismatch; inspect destination\n");return;
    }
    sys_print("HBGET PASS: saved and verified ");sys_print(local);sys_putchar('\n');
}

void net_app_hbput(const char *arg) {
    char base[96],peer[8],name[13],extra,path[128],local[16],hex[49],expected[65];
    /* The transport buffers headers before removing them. Preserve the same
     * header allowance used by the file-download buffer, off the shell stack. */
    static char reply[256+512];
    static const char digits[]="0123456789abcdef";
    _http_url_t room;
    if(!arg || sscanf(arg,"%95s %7s %12s %c",base,peer,name,&extra)!=3 ||
       !hb_room(base,&room) || !hb_peer(peer) || !hb_filename(name) || !net_is_connected()){
        sys_print("hbput HOST:PORT/h/ROOM TO ROOTFILE\n");return;
    }
    snprintf(local,sizeof local,"/%s",name);
    fat_file_t file;
    if(fat_open(local,&file)!=FAT_OK || !file.size || file.size>HB_FILE_MAX ||
       fat_read(&file,hb_file_data,file.size)!=(int32_t)file.size){
        sys_print("hbput: select an existing root file of 1..4096 bytes\n");return;
    }
    unsigned size=(unsigned)file.size,id=0,ack=0;
    uint8_t digest[32];
    hb_digest(hb_file_data,size,digest);sha256_hex(digest,expected);
    snprintf(path,sizeof path,"f/begin/pico/%s/%s/%u",peer,name,size);
    int got=hb_request(&room,path,reply,sizeof reply);
    if(got<=0 || sscanf(reply,"FILE id %u begin",&id)!=1 || !id){
        sys_print("hbput: offer not accepted; check relay status\n");return;
    }
    for(unsigned off=0;off<size;off+=24){
        unsigned n=size-off;if(n>24)n=24;
        for(unsigned i=0;i<n;++i){
            uint8_t v=hb_file_data[off+i];
            hex[2*i]=digits[v>>4];hex[2*i+1]=digits[v&15];
        }
        hex[2*n]=0;
        snprintf(path,sizeof path,"f/put/pico/%s/%u/%u/%s",peer,id,off,hex);
        got=hb_request(&room,path,reply,sizeof reply);
        if(got<=0 || sscanf(reply,"FILE received %u",&ack)!=1 || ack!=off+n)
            goto failed;
    }
    snprintf(path,sizeof path,"f/seal/pico/%s/%u",peer,id);
    got=hb_request(&room,path,reply,sizeof reply);
    if(got!=77 || memcmp(reply,"FILE SHA256 ",12) ||
       memcmp(reply+12,expected,64) || reply[76]!='\n')goto failed;
    sys_print("HBPUT PASS: sealed SHA256 ");sys_print(expected);sys_putchar('\n');
    return;
failed:
    sys_print("hbput: transfer not verified; inspect/discard explicit offer before retry\n");
}

/* Compute a stripe locally on Satchel/OS, rather than asking the relay. */
void net_app_hblife(const char *arg) {
    static const char hex[]="0123456789abcdef";
    uint8_t in[10],out[8];
    if(!arg){sys_print("hblife HEXROWS (3..10 bytes including two halos)\n");return;}
    size_t n=strlen(arg);
    if(n<6 || n>20 || n%2){sys_print("hblife: invalid length\n");return;}
    for(size_t i=0;i<n/2;++i){
        const char *hi=strchr(hex,tolower((unsigned char)arg[2*i]));
        const char *lo=strchr(hex,tolower((unsigned char)arg[2*i+1]));
        if(!hi||!lo){sys_print("hblife: invalid hex\n");return;}
        in[i]=(uint8_t)(((hi-hex)<<4)|(lo-hex));
    }
    n=hb_life_step(in,n/2,out);
    sys_print("HBLIFE ");
    for(size_t i=0;i<n;++i){
        sys_putchar(hex[out[i]>>4]);sys_putchar(hex[out[i]&15]);
    }
    sys_putchar('\n');
}

/* One explicitly requested Wi-Fi work unit. The relay supplies only
 * packed cells and a bounded token; never a command or executable. */
void net_app_hblifework(const char *arg) {
    _http_url_t room;
    char reply[256],token[9],rows[21],extra,path[80],result[17];
    static const char hex[]="0123456789abcdef";
    uint8_t in[10],out[8];
    if(!arg || !hb_room(arg,&room) || !net_is_connected()){
        sys_print("hblifework HOST:PORT/h/ROOM\n");return;
    }
    int got=hb_request(&room,"l/pico/work",reply,sizeof reply);
    if(got<=0){sys_print("hblifework: no response\n");return;}
    if(!strcmp(reply,"LIFE IDLE\n")){sys_print("LIFE IDLE\n");return;}
    if(sscanf(reply,"LIFE JOB %8s %20s %c",token,rows,&extra)!=2 ||
       strlen(token)!=8){sys_print("hblifework: invalid job\n");return;}
    for(size_t i=0;i<8;++i)if(!strchr(hex,token[i])){
        sys_print("hblifework: invalid token\n");return;
    }
    size_t n=strlen(rows);
    if(n<6 || n>20 || n%2){sys_print("hblifework: invalid rows\n");return;}
    for(size_t i=0;i<n/2;++i){
        const char *hi=strchr(hex,rows[2*i]),*lo=strchr(hex,rows[2*i+1]);
        if(!hi||!lo){sys_print("hblifework: invalid rows\n");return;}
        in[i]=(uint8_t)(((hi-hex)<<4)|(lo-hex));
    }
    n=hb_life_step(in,n/2,out);
    for(size_t i=0;i<n;++i){result[2*i]=hex[out[i]>>4];result[2*i+1]=hex[out[i]&15];}
    result[2*n]=0;
    snprintf(path,sizeof path,"l/pico/done/%s/%s",token,result);
    got=hb_request(&room,path,reply,sizeof reply);
    if(got!=14 || strcmp(reply,"LIFE ACCEPTED\n")){
        sys_print("hblifework: result not acknowledged\n");return;
    }
    sys_print("HBLIFE WIFI PASS\n");
}

/* ============================================================
 * wget — download a URL to a file on the SD card
 * ============================================================ */
void net_app_wget(const char *arg) {
    if (!arg || !*arg) {
        sys_print("Usage: wget <url> <file>\n");
        sys_print("  e.g. wget http://example.com/ /INDEX.HTM\n");
        sys_print("  e.g. wget https://example.com/ /INDEX.HTM (requires /CA.CRT)\n");
        return;
    }
    if (!net_is_connected()) {
        sys_print("wget: not connected to WiFi\n");
        return;
    }

    /* Split into URL and filename */
    char url_part[256] = "", file_part[128] = "";
    const char *sp = NULL;

    /* Find last space — everything after is the filename */
    for (const char *s = arg + strlen(arg) - 1; s > arg; s--) {
        if (*s == ' ') { sp = s; break; }
    }

    if (!sp) {
        sys_print("wget: missing output file\n");
        sys_print("Usage: wget <url> <file>\n");
        return;
    }

    size_t ulen = (size_t)(sp - arg);
    if (ulen > 255) ulen = 255;
    memcpy(url_part, arg, ulen);
    url_part[ulen] = '\0';
    sp++;
    while (*sp == ' ') sp++;
    strncpy(file_part, sp, 127);
    file_part[127] = '\0';

    _http_url_t url;
    if (!_http_parse_url(url_part, &url)) {
        sys_print("wget: invalid URL; use http:// or https:// host/path\n");
        return;
    }

    sys_print("Downloading ");
    sys_print(url.host);
    sys_print(url.path);
    sys_print(" -> ");
    sys_print(file_part);
    sys_putchar('\n');

    static char response[8192];
    int n = _http_get(&url, response, sizeof response, 20000);
    if (n <= 0) {
        sys_print("wget: download failed\n");
        return;
    }

    int rc = sys_fwrite(file_part, response, n);
    if (rc < 0) {
        sys_print("wget: file write failed\n");
        return;
    }

    char line[64];
    snprintf(line, sizeof line, "Saved %d bytes to %s", n, file_part);
    sys_print(line);
    sys_putchar('\n');
}

/* ============================================================
 * weather — fetch weather from wttr.in
 * ============================================================ */
void net_app_weather(const char *arg) {
    if (!net_is_connected()) {
        sys_print("weather: not connected to WiFi\n");
        return;
    }

    char path[128] = "/";
    if (arg && *arg) {
        snprintf(path, sizeof path, "/%s?format=3", arg);
    } else {
        strncpy(path, "/?format=3", sizeof path - 1);
        path[sizeof path - 1] = '\0';
    }

    sys_print("Fetching weather...\n");

    static char response[2048];
    int n = net_http_get("wttr.in", 80, path, response, sizeof response, 10000);
    if (n > 0) {
        for (int i = 0; i < n; i++) {
            char c = response[i];
            if (c == '\n' || (c >= ' ' && c < 127)) sys_putchar(c);
        }
        sys_putchar('\n');
    } else {
        sys_print("weather: request failed\n");
    }
}

/* ============================================================
 * irc — minimal IRC client
 * ============================================================ */
void net_app_irc(const char *arg) {
    if (!net_is_connected()) {
        sys_print("irc: not connected to WiFi\n");
        return;
    }

    char server[64] = "irc.libera.chat";
    uint16_t port = 6667;
    char nick[16] = "satchel";
    char channel[32] = "";

    /* Parse: irc [server [#channel [nick]]] */
    if (arg && *arg) {
        char buf[128];
        strncpy(buf, arg, 127);
        buf[127] = '\0';
        char *tok = strtok(buf, " ");
        if (tok) { strncpy(server, tok, 63); server[63] = '\0'; }
        tok = strtok(NULL, " ");
        if (tok) { strncpy(channel, tok, 31); channel[31] = '\0'; }
        tok = strtok(NULL, " ");
        if (tok) { strncpy(nick, tok, 15); nick[15] = '\0'; }
    }

    sys_print("Connecting to ");
    sys_print(server);
    sys_print("...\n");

    uint32_t ip;
    if (net_dns_resolve(server, &ip, 5000) < 0) {
        sys_print("irc: DNS failed\n");
        return;
    }

    net_tcp_t *conn = net_tcp_connect(ip, port, 10000);
    if (!conn) {
        sys_print("irc: connection failed\n");
        return;
    }

    /* Send NICK and USER. cmd is sized to safely hold a full incoming
       512-byte IRC line plus formatting prefix. */
    char cmd[640];
    snprintf(cmd, sizeof cmd, "NICK %s\r\n", nick);
    net_tcp_send(conn, cmd, strlen(cmd));
    snprintf(cmd, sizeof cmd, "USER %s 0 * :Satchel/OS IRC\r\n", nick);
    net_tcp_send(conn, cmd, strlen(cmd));

    /* Join channel if specified */
    if (channel[0]) {
        sleep_ms(1000);
        net_poll();
        snprintf(cmd, sizeof cmd, "JOIN %s\r\n", channel);
        net_tcp_send(conn, cmd, strlen(cmd));
    }

    sys_print("Connected. Type /quit to exit, /join #channel, /msg nick text\n");

    char line[256];
    int lidx = 0;

    for (;;) {
        /* Check for incoming data */
        char rxbuf[512];
        int n = net_tcp_recv(conn, rxbuf, sizeof rxbuf - 1, 100);
        if (n > 0) {
            rxbuf[n] = '\0';

            /* Handle PING. Sized to safely echo a full 512-byte IRC line. */
            if (!strncmp(rxbuf, "PING ", 5)) {
                char pong[520];
                snprintf(pong, sizeof pong, "PONG %s", rxbuf + 5);
                net_tcp_send(conn, pong, strlen(pong));
            }

            /* Display received lines (strip formatting) */
            for (int i = 0; i < n; i++) {
                char c = rxbuf[i];
                if (c == '\n') { sys_putchar('\n'); }
                else if (c >= ' ' && c < 127) sys_putchar(c);
            }
        }

        /* Check for keyboard input */
        int ch = kbd_getc();
        if (ch < 0) { watchdog_update(); net_poll(); continue; }

        if (ch == '\r' || ch == '\n') {
            sys_putchar('\n');
            line[lidx] = '\0';

            if (!strcmp(line, "/quit")) {
                net_tcp_send(conn, "QUIT :bye\r\n", 11);
                break;
            }
            if (!strncmp(line, "/join ", 6)) {
                snprintf(cmd, sizeof cmd, "JOIN %s\r\n", line + 6);
                net_tcp_send(conn, cmd, strlen(cmd));
                strncpy(channel, line + 6, sizeof channel - 1);
                channel[sizeof channel - 1] = '\0';
            } else if (!strncmp(line, "/msg ", 5)) {
                snprintf(cmd, sizeof cmd, "PRIVMSG %s\r\n", line + 5);
                net_tcp_send(conn, cmd, strlen(cmd));
            } else if (line[0] == '/') {
                /* Raw IRC command */
                snprintf(cmd, sizeof cmd, "%s\r\n", line + 1);
                net_tcp_send(conn, cmd, strlen(cmd));
            } else if (channel[0] && lidx > 0) {
                /* Send to current channel */
                snprintf(cmd, sizeof cmd, "PRIVMSG %s :%s\r\n", channel, line);
                net_tcp_send(conn, cmd, strlen(cmd));
            }
            lidx = 0;
        } else if (ch == 8 || ch == 127) {
            if (lidx > 0) { lidx--; sys_putchar(8); sys_putchar(' '); sys_putchar(8); }
        } else if (ch == 0x03) { /* Ctrl+C */
            net_tcp_send(conn, "QUIT :bye\r\n", 11);
            break;
        } else if (lidx < 255) {
            line[lidx++] = (char)ch;
            sys_putchar((char)ch);
        }
    }

    net_tcp_close(conn);
    sys_print("IRC disconnected\n");
}

/* ============================================================
 * netstat — show connection pool status
 * ============================================================ */
void net_app_netstat(const char *arg) {
    (void)arg;
    sys_print("Network status:\n");
    if (net_is_connected()) {
        net_ifinfo_t info;
        net_get_ifinfo(&info);
        char ip[16];
        net_ip_to_str(info.ip, ip, sizeof ip);
        /* sized to fit IP (15) + max SSID (32) + decoration */
        char line[96];
        snprintf(line, sizeof line, "  wlan0: UP  %s  SSID: %s", ip, _wifi_ssid);
        sys_print(line);
        sys_putchar('\n');
    } else {
        sys_print("  wlan0: DOWN\n");
    }
    if (net_ntp_valid()) {
        int h, m, s;
        net_ntp_time(&h, &m, &s);
        char line[32];
        snprintf(line, sizeof line, "  NTP:   %02d:%02d:%02d UTC", h, m, s);
        sys_print(line);
        sys_putchar('\n');
    } else {
        sys_print("  NTP:   not synced\n");
    }
}

/* ============================================================
 * telnet — minimal telnet client
 * ============================================================ */
void net_app_telnet(const char *arg) {
    if (!arg || !*arg) {
        sys_print("Usage: telnet <host> [port]\n");
        return;
    }
    if (!net_is_connected()) {
        sys_print("telnet: not connected to WiFi\n");
        return;
    }

    char host[128] = "";
    uint16_t port = 23;
    const char *sp = strchr(arg, ' ');
    if (sp) {
        size_t hlen = (size_t)(sp - arg);
        if (hlen > 127) hlen = 127;
        memcpy(host, arg, hlen);
        host[hlen] = '\0';
        port = (uint16_t)atoi(sp + 1);
        if (port == 0) port = 23;
    } else {
        strncpy(host, arg, 127);
        host[127] = '\0';
    }

    sys_print("Connecting to ");
    sys_print(host);
    sys_print("...\n");

    uint32_t ip;
    if (net_dns_resolve(host, &ip, 5000) < 0) {
        sys_print("telnet: DNS failed\n");
        return;
    }

    net_tcp_t *conn = net_tcp_connect(ip, port, 10000);
    if (!conn) {
        sys_print("telnet: connection failed\n");
        return;
    }

    sys_print("Connected. Ctrl+C to disconnect.\n");

    for (;;) {
        /* Receive */
        char rxbuf[512];
        int n = net_tcp_recv(conn, rxbuf, sizeof rxbuf - 1, 100);
        if (n > 0) {
            for (int i = 0; i < n; i++) {
                char c = rxbuf[i];
                /* Skip telnet negotiation bytes (IAC = 0xFF) */
                if ((uint8_t)c == 0xFF) { i += 2; continue; }
                if (c == '\n' || (c >= ' ' && c < 127) || c == '\t' || c == '\r')
                    sys_putchar(c);
            }
        }

        /* Send keyboard input */
        int ch = kbd_getc();
        if (ch < 0) { watchdog_update(); net_poll(); continue; }
        if (ch == 0x03) break; /* Ctrl+C */
        char c = (char)ch;
        if (ch == '\r') {
            net_tcp_send(conn, "\r\n", 2);
            sys_putchar('\n');
        } else {
            net_tcp_send(conn, &c, 1);
            sys_putchar(c);
        }
    }

    net_tcp_close(conn);
    sys_print("\nConnection closed\n");
}

#endif /* PICO_CYW43_SUPPORTED */
