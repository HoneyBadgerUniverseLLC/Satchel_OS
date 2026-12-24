// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "mapp.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
extern int32_t mapp_main(const mapp_api_t *, int32_t, char **);
static const char *keys; static char **lines;static int line_count,line_at,key_at;static uint32_t now;static int active,frames;
static void clear(void){}
static void print(const char*s){fputs(s,stdout);}
static void color(uint32_t f,uint32_t b){(void)f;(void)b;}
static void cursor(int32_t x,int32_t y){assert(x>=0&&x<40&&y>=0&&y<20);}
static int32_t key(void){assert(keys[key_at]);return (unsigned char)keys[key_at++];}
static int32_t poll(void){return -1;}
static int32_t line(const char *prompt,char *buf,uint32_t cap){(void)prompt;assert(line_at<line_count);size_t n=strlen(lines[line_at]);if(n>=cap)n=cap-1;memcpy(buf,lines[line_at++],n);buf[n]=0;return (int32_t)n;}
static uint32_t caps(void){return MAPP_CAP_DISPLAY|MAPP_CAP_KEYS|MAPP_CAP_TIMER|MAPP_CAP_GFX|MAPP_CAP_YIELD;}
static uint32_t millis(void){return now;}
static void sleep_mock(uint32_t ms){now+=ms*20;}
static void yield_mock(void){}
static void *create(uint16_t w,uint16_t h){assert(w==160&&h==160&&!active);active=1;return &active;}
static void destroy(void*p){assert(p==&active&&active);active=0;}
static void gfxclear(void*p,uint8_t c){(void)c;assert(p==&active&&active);}
static void rect(void*p,int32_t x,int32_t y,int32_t w,int32_t h,uint8_t c){(void)c;assert(p==&active&&active&&x>=0&&y>=0&&w>0&&h>0&&x+w<=160&&y+h<=160);}
static void palette(uint8_t i,uint32_t rgb){(void)i;assert(rgb<=0xffffff);}
static void present(void*p,int32_t x,int32_t y){assert(p==&active&&active&&x==80&&y==66);frames++;}
int main(int argc,char**argv){assert(argc>=2);keys=argv[1];lines=argv+2;line_count=argc-2;now=0xfffff000u;const mapp_api_t a={.size=sizeof(a),.version=3,.display_clear=clear,.display_print=print,.display_set_color=color,.display_set_cursor=cursor,.keyboard_read=key,.keyboard_try_read=poll,.keyboard_read_line=line,.capabilities=caps,.timer_millis=millis,.timer_sleep=sleep_mock,.yield=yield_mock,.gfx_create=create,.gfx_destroy=destroy,.gfx_clear=gfxclear,.gfx_rect=rect,.gfx_fill_rect=rect,.gfx_palette=palette,.gfx_present=present};
assert(mapp_main(NULL,0,NULL)==-1);assert(mapp_main(&a,0,NULL)==0);assert(!active&&line_at==line_count&&keys[key_at]==0);printf("\n[frames=%d]\n",frames);return 0;}