/*
 * netapps.h — Network application commands for Satchel/OS
 *
 * Only available when PICO_CYW43_SUPPORTED is defined (Pico 2W).
 */

#pragma once

#ifdef PICO_CYW43_SUPPORTED
#include <stdbool.h>

void net_app_wifi(const char *arg);
void net_app_ping(const char *arg);
void net_app_ifconfig(const char *arg);
void net_app_ntp(const char *arg);
void net_app_dns(const char *arg);
void net_app_fetch(const char *arg);
void net_app_web(const char *arg);
void net_app_navigator(const char *arg);
bool net_app_rconsole(const char *arg);
void media_radio_play(const char *arg);
void net_app_hblink(const char *arg);
void net_app_hbcat(const char *arg);
void net_app_commander2(const char *arg);
void net_app_hbdir(const char *arg);
void net_app_hbget(const char *arg);
void net_app_hbput(const char *arg);
void net_app_hblife(const char *arg);
void net_app_hblifework(const char *arg);
void net_app_wget(const char *arg);
void net_app_weather(const char *arg);
void net_app_irc(const char *arg);
void net_app_netstat(const char *arg);
void net_app_telnet(const char *arg);

/* Try to connect to any saved WiFi network. Returns 0 on success.
 * Loads the onboard vault on first call. */
int  net_app_wifi_autoconnect(void);
void net_app_wifi_startup(void);

#endif /* PICO_CYW43_SUPPORTED */
