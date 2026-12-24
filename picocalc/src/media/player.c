// SPDX-License-Identifier: GPL-3.0-only
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include "fat.h"
#include "audio.h"
#include "core/audio_levels.h"
#ifndef MEDIA_TEST
#include "sd.h"
#include "lcd.h"
#include "kbd.h"
#include "ui/ui.h"
#include "pico/stdlib.h"
#include "hardware/watchdog.h"
#endif
#define MINIMP3_IMPLEMENTATION
#define MINIMP3_NO_SIMD
#define MINIMP3_ONLY_MP3
#include "minimp3.h"
#include "tjpgd.h"

static bool exit_requested, audio_active, local_mp3;
static uint8_t local_volume;
static uint32_t media_key_poll_ms;
static bool media_buffer_ready;
static uint32_t media_read_us, media_decode_us, media_control_us, media_frames;
static bool music_app_controls(bool hold);
static bool music_app_skip(int ch);
static void music_progress(const fat_file_t *f);

static void media_controls(bool hold) {
    if(music_app_controls(hold))return;
    if (local_mp3) {
        char hint[40];
        snprintf(hint, sizeof hint, "%u%% +/-  Space %s  Esc stop",
                 (unsigned)local_volume, hold ? "resume" : "pause");
        ui_footer(hint);
    } else ui_footer(hold ? "Space resume   Esc stop" : "Space pause   Esc stop");
}
static bool control(void) {
    bool hold = false;
    do {
        watchdog_update();
        int ch = getchar_timeout_us(0);
        uint32_t now = to_ms_since_boot(get_absolute_time());
        if (ch < 0 && (!local_mp3 || (uint32_t)(now - media_key_poll_ms) >= 50)) {
            media_key_poll_ms = now;
            uint32_t before = time_us_32();
            ch = kbd_getc();
            media_control_us += time_us_32() - before;
        }
        if (ch == 27 || ch == 3 || ch == 24 || ch == 'q' || music_app_skip(ch)) exit_requested = true;
        if (ch == ' ') {
            hold = !hold;
            if (audio_active) audio_stream_pause(hold || !media_buffer_ready);
            media_controls(hold);
        }
        if (local_mp3 && (ch == '+' || ch == '=' || ch == '-')) {
            if (ch == '-' && local_volume >= 10) local_volume -= 10;
            if (ch != '-' && local_volume <= 90) local_volume += 10;
            media_controls(hold);
        }
        if (hold) sleep_ms(10);
    } while (hold && !exit_requested);
    return !exit_requested;
}

typedef struct {
    mp3dec_t decoder;
    mp3dec_scratch_t scratchpad;
    int16_t samples[MINIMP3_MAX_SAMPLES_PER_FRAME];
    uint8_t input[4096];
    unsigned capacity;
    audio_frame_t ring[];
} music_t;

static music_t *music_allocate(unsigned capacity) {
    music_t *m = calloc(1, sizeof *m + capacity * sizeof(audio_frame_t));
    if (m) m->capacity = capacity;
    return m;
}

static bool music_decode(fat_file_t *file, music_t *m) {
    unsigned used = 0, phase = 0, frames = 0;
    media_read_us = media_decode_us = media_control_us = media_frames = 0;
    media_key_poll_ms = to_ms_since_boot(get_absolute_time()) - 50;
    mp3dec_init(&m->decoder);
    if (!audio_stream_start(m->ring)) return false;
    audio_active = true;
    media_buffer_ready = false;
    audio_stream_pause(true);
    unsigned queued = 0;
    while (control()) {
        unsigned need = sizeof m->input - used;
        uint32_t left = file->size - file->cur_offset;
        if (used >= 2048) need = 0;
        if (need > left) need = left;
        if (need) {
            uint32_t before = time_us_32();
            int32_t got = fat_read(file, m->input + used, need);
            media_read_us += time_us_32() - before;
            if (got != (int32_t)need) return false;
        }
        used += need;
        music_progress(file);
        if (!used) break;
        mp3dec_frame_info_t info = {0};
        uint32_t decode_start = time_us_32();
        int n = mp3dec_decode_frame(&m->decoder, m->input, (int)used, m->samples, &info,
                                    &m->scratchpad);
        media_decode_us += time_us_32() - decode_start;
        if (info.frame_bytes <= 0 || (unsigned)info.frame_bytes > used) return false;
        unsigned take = (unsigned)info.frame_bytes;
        if (!n && take == used && file->cur_offset < file->size)
            take = used > 1536 ? used - 1536 : used;
        used -= take;
        memmove(m->input, m->input + take, used);
        if (!n) continue;
        if (info.layer != 3 || n > 1152 || info.channels < 1 || info.channels > 2 ||
            info.hz < 8000 || info.hz > 48000)
            return false;
        ++frames;
        ++media_frames;
        for (int i = 0; i < n; i++) {
            int16_t left = m->samples[i * info.channels];
            int16_t right = info.channels == 2 ? m->samples[i * 2 + 1] : left;
            phase += 16000;
            while (phase >= (unsigned)info.hz) {
                phase -= (unsigned)info.hz;
                if (++queued == STREAM_CAPACITY / 2) {
                    media_buffer_ready = true;
                    audio_stream_pause(false);
                }
                while (!audio_stream_push((audio_frame_t){audio_pcm16(left, local_volume), audio_pcm16(right, local_volume)})) {
                    if (!control()) return false;
                    sleep_ms(1);
                }
            }
        }
    }
    media_buffer_ready = true;
    audio_stream_pause(false);
    while (!audio_stream_empty() && control())
        sleep_ms(1);
    printf("MP3 timing frames=%lu read_us=%lu decode_us=%lu keys_us=%lu\n", (unsigned long)media_frames, (unsigned long)media_read_us, (unsigned long)media_decode_us, (unsigned long)media_control_us);
    return frames != 0;
}

static bool music(fat_file_t *file, music_t *m) {
    sd_media_fast_begin();
    bool ok = music_decode(file, m);
    sd_media_fast_end();
    return ok;
}

// Original portable-player interface, with rectangular transport keys.
#define MUSIC_CAP 64
#define M_BG LCD_RGB(218,225,221)
#define M_EDGE LCD_RGB(42,65,70)
#define M_SCREEN LCD_RGB(28,46,45)
#define M_TEXT LCD_RGB(222,247,199)
#define M_ACCENT LCD_RGB(230,161,71)
typedef struct {
    char short_name[13], label[33];
    uint32_t size;
} music_entry_t;
typedef struct {
    music_entry_t entry[MUSIC_CAP];
    unsigned count, selected, skipped, progress;
    char folder[192];
    bool playing, paused;
    int move;
    uint32_t last_progress;
} music_library_t;
static music_library_t *music_ui;
static void music_ui_status(const char *state);
static void music_progress(const fat_file_t *f);
static void music_text(int x,int y,const char *s,unsigned max,uint32_t fg,uint32_t bg) {
    char b[41]; snprintf(b,sizeof b,"%.*s",(int)max,s);
    lcd_draw_str(x,y,b,fg,bg);
}
static void music_face(void) {
    lcd_fill_rect(0,0,320,320,M_BG);
    lcd_draw_rect(4,4,312,312,M_EDGE);
    lcd_fill_rect(11,11,298,25,M_EDGE);
    lcd_draw_str(19,16,"M U S I C",M_TEXT,M_EDGE);
    lcd_draw_str(220,16,"SATCHEL",M_TEXT,M_EDGE);
    lcd_fill_rect(12,42,296,190,M_EDGE);
    lcd_fill_rect(18,48,284,178,M_SCREEN);
    for(unsigned i=0;i<3;i++){
        unsigned x=18+96*i;
        lcd_fill_rect(x,243,92,39,M_EDGE);
        lcd_draw_rect(x+2,245,88,35,M_ACCENT);
    }
    lcd_draw_str(30,257,"< PREV",M_TEXT,M_EDGE);
    lcd_draw_str(126,257,"PLAY",M_TEXT,M_EDGE);
    lcd_draw_str(224,257,"NEXT >",M_TEXT,M_EDGE);
    lcd_draw_str(16,289,"Arrows  Enter/Space  +/- Vol",M_EDGE,M_BG);
    lcd_draw_str(16,304,"R Refresh   Esc Back / Exit",M_EDGE,M_BG);
}
static void music_ui_status(const char *state) {
    if(!music_ui)return;
    char b[40];
    lcd_fill_rect(18,185,284,41,M_SCREEN);
    snprintf(b,sizeof b,"%s  VOL %u%%",state,(unsigned)local_volume);
    music_text(23,187,b,34,M_TEXT,M_SCREEN);
    lcd_draw_rect(23,208,274,8,M_TEXT);
    unsigned w=272*music_ui->progress/100;
    if(w)lcd_fill_rect(24,209,w,6,M_ACCENT);
}
static bool music_is_mp3(const char *s) {
    size_t n=strlen(s);
    return n>4&&s[n-4]=='.'&&(s[n-3]=='m'||s[n-3]=='M')&&(s[n-2]=='p'||s[n-2]=='P')&&s[n-1]=='3';
}
static void music_collect(const char *short_name,const char *long_name,uint32_t size,bool dir,void *ctx) {
    music_library_t *m=ctx;
    if(dir||!short_name||!music_is_mp3(short_name)||strlen(short_name)>=sizeof m->entry[0].short_name)return;
    if(m->count==MUSIC_CAP){m->skipped++;return;}
    music_entry_t *e=&m->entry[m->count++];
    snprintf(e->short_name,sizeof e->short_name,"%s",short_name);
    const char *label=long_name&&*long_name?long_name:short_name;
    snprintf(e->label,sizeof e->label,"%.32s",label);
    for(char *p=e->label;*p;p++)if((unsigned char)*p<32||(unsigned char)*p>126)*p='?';
    e->size=size;
}
static void music_scan(void) {
    music_library_t *m=music_ui;
    m->selected=m->count=m->skipped=0;
    if(fat_ls_ex(m->folder,music_collect,m)!=FAT_OK)m->count=0;
    for(unsigned i=1;i<m->count;i++){
        music_entry_t e=m->entry[i];unsigned j=i;
        while(j&&strcmp(m->entry[j-1].label,e.label)>0){m->entry[j]=m->entry[j-1];j--;}
        m->entry[j]=e;
    }
}
static void music_list(void) {
    music_library_t *m=music_ui;
    lcd_fill_rect(18,48,284,137,M_SCREEN);
    char b[40];snprintf(b,sizeof b,"%u tracks   %s",m->count,m->skipped?"+ more (limit)":"SD library");
    music_text(23,51,b,34,M_TEXT,M_SCREEN);
    if(!m->count){
        music_text(23,79,"No MP3 files here",34,M_TEXT,M_SCREEN);
        music_text(23,99,"Copy files to SD /MUSIC",34,M_TEXT,M_SCREEN);
        music_text(23,119,"Press R to rescan",34,M_TEXT,M_SCREEN);
    } else {
        unsigned first=m->selected/6*6;
        for(unsigned i=first;i<m->count&&i<first+6;i++){
            unsigned y=72+(i-first)*18;
            bool sel=i==m->selected;
            if(sel)lcd_fill_rect(20,y-1,280,16,M_EDGE);
            snprintf(b,sizeof b,"%c %.31s",sel?'>':' ',m->entry[i].label);
            music_text(23,y,b,34,sel?M_ACCENT:M_TEXT,sel?M_EDGE:M_SCREEN);
        }
    }
    m->progress=0;music_ui_status("Ready");
}
static void music_now(void) {
    music_library_t *m=music_ui;
    char b[40];
    lcd_fill_rect(18,48,284,137,M_SCREEN);
    music_text(23,54,"NOW PLAYING",34,M_ACCENT,M_SCREEN);
    music_text(23,83,m->entry[m->selected].label,34,M_TEXT,M_SCREEN);
    snprintf(b,sizeof b,"Track %u of %u",m->selected+1,m->count);
    music_text(23,108,b,34,M_TEXT,M_SCREEN);
    snprintf(b,sizeof b,"%lu KiB",(unsigned long)(m->entry[m->selected].size/1024));
    music_text(23,132,b,34,M_TEXT,M_SCREEN);
    music_ui_status("Playing");
}
static void music_progress(const fat_file_t *f) {
    if(!music_ui||!music_ui->playing||!f->size)return;
    unsigned p=(unsigned)(((uint64_t)f->cur_offset*100u)/f->size);
    uint32_t now=to_ms_since_boot(get_absolute_time());
    if(p>100)p=100;
    if(p>=music_ui->progress+10&&now-music_ui->last_progress>=750){
        music_ui->progress=p;music_ui->last_progress=now;
        unsigned w=272*p/100;if(w)lcd_fill_rect(24,209,w,6,M_ACCENT);
    }
}
static int music_key(void) {
    for(;;){watchdog_update();int c=getchar_timeout_us(0);if(c<0)c=kbd_getc();if(c>0)return c;sleep_ms(10);}
}
void media_music_app(const char *arg) {
    music_ui=calloc(1,sizeof *music_ui);
    if(!music_ui){printf("music: insufficient memory\n");return;}
    music_library_t *m=music_ui;
    const char *folder=arg&&*arg?arg:"/MUSIC";
    if(folder[0]!='/'||strlen(folder)>=sizeof m->folder){printf("music: specify an absolute SD folder\n");free(m);music_ui=NULL;return;}
    strcpy(m->folder,folder);
    bool old=ui_fullscreen();ui_set_fullscreen(true);local_volume=70;
    music_scan();music_face();music_list();
    for(;;){
        int c=music_key();
        if(c==27||c==3||c=='q'||c=='Q')break;
        if(c=='r'||c=='R'){music_scan();music_list();continue;}
        if(c=='+'||c=='='||c=='-'){
            if(c=='-'&&local_volume>=10)local_volume-=10;
            if(c!='-'&&local_volume<=90)local_volume+=10;
            music_ui_status("Ready");continue;
        }
        if(!m->count)continue;
        if(c==0xB5||c==0xB6||c=='h'||c=='k')m->selected=(m->selected+m->count-1)%m->count;
        else if(c==0xB4||c==0xB7||c=='j'||c=='l')m->selected=(m->selected+1)%m->count;
        else if(c==13||c==10||c==' '){
            do {
                fat_file_t f;char path[210];
                snprintf(path,sizeof path,"%s%s%s",m->folder,m->folder[strlen(m->folder)-1]=='/'?"":"/",m->entry[m->selected].short_name);
                m->move=0;music_t *w=NULL;
                if(fat_open(path,&f)!=FAT_OK){music_ui_status("Cannot read track");break;}
                if(!(w=music_allocate(STREAM_CAPACITY))){music_ui_status("Low memory");break;}
                exit_requested=audio_active=false;local_mp3=true;m->playing=true;m->progress=0;m->last_progress=0;
                music_now();bool ok=music(&f,w);
                if(audio_active){printf("music: missing samples %lu\n",(unsigned long)audio_stream_stop());audio_active=false;}
                free(w);m->playing=false;
                if(m->move){m->selected=(m->selected+m->count+m->move)%m->count;}
                else {music_list();music_ui_status(exit_requested?"Stopped":ok?"Finished":"Invalid MP3");}
            }while(m->move);
            continue;
        }else continue;
        music_list();
    }
    music_ui=NULL;free(m);ui_clear();ui_set_fullscreen(old);
}

static bool music_app_controls(bool hold) {
    if(!music_ui||!music_ui->playing)return false;
    music_ui_status(hold?"Paused":"Playing");return true;
}
static bool music_app_skip(int ch) {
    if(!music_ui||!music_ui->playing)return false;
    if(ch==0xB6||ch=='h')music_ui->move=-1;
    else if(ch==0xB7||ch=='l')music_ui->move=1;
    return music_ui->move!=0;
}

#ifdef PICO_CYW43_SUPPORTED
#include "net.h"
#include "netapps.h"
#include "core/radio_http.h"
#include "core/radio_library.h"
#define CASE LCD_RGB(219,181,126)
#define TRIM LCD_RGB(112,64,40)
#define GLASS LCD_RGB(33,47,39)
#define INK LCD_RGB(245,222,163)
static radio_library_t *lib;
static const char *station_name(void) { return lib->selected==lib->count ? "Offline demo" : lib->station[lib->selected].name; }
static void radio_text(int x,int y,const char *s,unsigned max,uint32_t fg,uint32_t bg) {
    char text[41]; if(max>40)max=40;
    snprintf(text,sizeof text,"%.*s",(int)max,s); lcd_draw_str(x,y,text,fg,bg);
}
static void radio_status(const char *state,const char *title) {
    lcd_fill_rect(18,115,284,38,GLASS);
    radio_text(22,116,state,34,INK,GLASS);
    radio_text(22,134,title?title:"",34,INK,GLASS);
}
static void radio_face(void) {
    lcd_fill_rect(0,0,320,320,CASE);
    lcd_draw_rect(3,3,314,314,TRIM);
    lcd_fill_rect(9,9,302,24,TRIM); lcd_draw_str(18,13,"R A D I O",INK,TRIM);
    lcd_draw_str(215,13,"SATCHEL 5",INK,TRIM);
    lcd_fill_rect(12,39,296,118,TRIM); lcd_fill_rect(18,45,284,108,GLASS);
    lcd_fill_rect(14,169,292,78,TRIM);
    for(int y=175;y<243;y+=7) {lcd_draw_hline(20,y,280,CASE); watchdog_update();}
    // Two knurled controls, speaker grille, and operating legends.
    for(int k=0;k<2;k++){
        int x=44+234*k;
        for(int dy=-19;dy<=19;dy++){
            int dx=19;while(dx*dx+dy*dy>400)dx--;
            lcd_draw_hline(x-dx,258+dy,2*dx+1,GLASS);
        }
        lcd_draw_hline(x-8,258,17,INK); lcd_draw_vline(x,246,13,INK);
    }
    lcd_draw_str(74,250,"TUNE    VOL",TRIM,CASE);
    lcd_draw_str(10,281,"Enter Play  +/- Vol  P List  Esc",TRIM,CASE);
    lcd_draw_str(10,299,"A/E/D Edit F Fav I/X File R Reset",TRIM,CASE);
}
static void radio_tune(const char *status) {
    char b[40];
    lcd_fill_rect(18,45,284,69,GLASS);
    for(unsigned i=0;i<=20;i++)lcd_draw_vline(26+i*13,50,i%5?5:12,INK);
    unsigned x=26+(lib->count?260*lib->selected/lib->count:0);
    lcd_fill_rect(x,47,3,19,LCD_ORANGE);
    snprintf(b,sizeof b,"%02u/%02u  %s%s",lib->selected+1,lib->count+1,station_name(),
        lib->selected<lib->count&&lib->station[lib->selected].favorite?" *":"");
    radio_text(22,71,b,34,INK,GLASS);
    snprintf(b,sizeof b,"VOLUME %3u%%",lib->volume); radio_text(22,94,b,34,INK,GLASS);
    radio_status(status,"");
}
static bool radio_write(const char *path,const radio_library_t *l) {
    char *b=malloc(RADIO_FILE_MAX); if(!b)return false;
    int n=radio_encode(l,b,RADIO_FILE_MAX);
    bool ok=n>=0&&fat_write_atomic(path,(const uint8_t*)b,n)==FAT_OK; free(b); return ok;
}
static bool radio_read(const char *path,radio_library_t *l) {
    fat_file_t f; if(fat_open(path,&f)!=FAT_OK || f.size>=RADIO_FILE_MAX)return false;
    char *b=malloc(RADIO_FILE_MAX); if(!b)return false;
    bool ok=fat_read(&f,b,f.size)==(int32_t)f.size&&radio_decode(l,b,f.size); free(b);return ok;
}
static int radio_key(void) {
    for(;;){watchdog_update(); int c=getchar_timeout_us(0); if(c<0)c=kbd_getc(); if(c>0)return c; sleep_ms(10);}
}
static bool radio_confirm(const char *msg) {
    radio_status(msg,"Y confirm / any key cancel"); int c=radio_key(); return c=='y'||c=='Y';
}
static bool radio_field(char *s,unsigned limit,const char *label) {
    unsigned n=strlen(s);
    for(;;){
        lcd_fill_rect(18,71,284,80,GLASS);
        radio_text(22,72,label,34,INK,GLASS);
        unsigned off=n>31?n-31:0;
        radio_text(22,89,s+off,32,INK,GLASS);
        lcd_draw_str(22,117,"Enter OK  Esc cancel",INK,GLASS);
        int c=radio_key();
        if(c==27||c==3)return false;
        if(c==13||c==10)return true;
        if((c==8||c==127)&&n)s[--n]=0;
        else if(c>=32&&c<=126&&n<limit){s[n++]=c;s[n]=0;}
    }
}
static void radio_edit(bool add) {
    if((add&&lib->count==RADIO_CAP)||(!add&&lib->selected==lib->count)){radio_status("No editable station","");return;}
    radio_station_t s={0}; if(!add)s=lib->station[lib->selected];
    if(!radio_field(s.name,24,"Station name")||!radio_field(s.url,192,"HTTP MP3 URL")){radio_tune("Cancelled");return;}
    if(!radio_station_valid(&s)){radio_tune("Invalid name or HTTP URL");return;}
    if(add)lib->selected=lib->count++;
    lib->station[lib->selected]=s;
    radio_tune(radio_write("/RADIO.CFG",lib)?"Saved":"SD write failed");
}
static void radio_list(void) {
    unsigned offset;
    for(;;){
        lcd_fill_rect(18,45,284,108,GLASS);
        offset=lib->selected/5*5;
        for(unsigned i=offset;i<=lib->count&&i<offset+5;i++){
            char b[38];snprintf(b,sizeof b,"%c %s%s",i==lib->selected?'>':' ',i==lib->count?"Offline demo":lib->station[i].name,i<lib->count&&lib->station[i].favorite?" *":"");
            radio_text(22,48+(i-offset)*19,b,34,INK,GLASS);
        }
        int c=radio_key();
        if(c==27||c==13||c==10)break;
        if(c==0xB4||c==0xB7||c=='j'||c=='l')lib->selected=(lib->selected+1)%(lib->count+1);
        if(c==0xB5||c==0xB6||c=='k'||c=='h')lib->selected=(lib->selected+lib->count)%(lib->count+1);
    }
    radio_tune(radio_write("/RADIO.CFG",lib)?"Tuned":"SD write failed");
}


typedef enum { RADIO_END, RADIO_STOP, RADIO_RETRY, RADIO_BAD } radio_result_t;
typedef struct {
    radio_http_t http;
    net_tcp_t *conn;
    unsigned volume;
    bool stop, ended;
    uint32_t last_data, last_audio, last_key;
    const char *screen_state;
    char screen_title[96];
    unsigned screen_volume;
} radio_t;

static void radio_screen(const radio_url_t *url, radio_t *r, const char *state) {
    bool first = !r->screen_state;
    bool state_changed = first || strcmp(r->screen_state, state) != 0;
    bool title_changed = first || strcmp(r->screen_title, r->http.title) != 0;
    bool volume_changed = first || r->screen_volume != r->volume;
    if (!state_changed && !title_changed && !volume_changed) return;
    r->screen_state = state; // All callers supply static state strings.
    memcpy(r->screen_title, r->http.title, sizeof r->screen_title);
    r->screen_volume = r->volume;
    char vol[24];
    if (lib) {
        lib->volume = r->volume;
        if (volume_changed) {
            snprintf(vol, sizeof vol, "VOLUME %3u%%", r->volume);
            radio_text(22,94,vol,34,INK,GLASS);
        }
        if (state_changed || title_changed) radio_status(state,r->http.title);
        return;
    }
    if (state_changed) ui_header("Internet Radio", state);
    if (first) {
        ui_row(2, "Station", UI_MUTED);
        ui_row(3, url->host, UI_TEXT);
        ui_row(5, "Now playing", UI_MUTED);
        ui_footer("+/- Volume   Esc Stop");
    }
    if (title_changed) ui_row(6, *r->http.title ? r->http.title : "-", UI_TEXT);
    if (volume_changed) {
        snprintf(vol, sizeof vol, "%u%%", r->volume);
        ui_row(8, vol, UI_TEXT);
    }
}
static bool radio_control(radio_t *r, const radio_url_t *url) {
    watchdog_update();
    int ch = getchar_timeout_us(0);
    uint32_t now = to_ms_since_boot(get_absolute_time());
    if (ch < 0 && now - r->last_key >= 100u) { r->last_key = now; ch = kbd_getc(); }
    if (ch == 27 || ch == 3 || ch == 24 || ch == 'q' || ch == 'Q' || ch == ' ') r->stop = true;
    unsigned before = r->volume;
    if ((ch == '+' || ch == '=') && r->volume <= 90) r->volume += 10;
    if (ch == '-' && r->volume >= 10) r->volume -= 10;
    if (before != r->volume || r->http.title_changed) {
        r->http.title_changed = false;
        radio_screen(url, r, r->screen_state ? r->screen_state : "Connecting");
    }
    return !r->stop;
}
static radio_result_t radio_fill(radio_t *r, const radio_url_t *url,
                                 music_t *m, unsigned *used, bool read_ahead) {
    uint8_t chunk[1460];
    // During full PCM queue waits, accept available network data into the
    // remaining compressed-input space without waiting for another packet.
    unsigned target = read_ahead ? sizeof m->input : 2048u;
    while (*used < target && !r->ended) {
        if (!radio_control(r, url)) return RADIO_STOP;
        uint32_t now = to_ms_since_boot(get_absolute_time());
        if (now - r->last_data >= 5000 || now - r->last_audio >= 10000)
            return RADIO_RETRY;
        size_t cap = sizeof m->input - *used;
        if (cap > sizeof chunk) cap = sizeof chunk;
        int n = net_tcp_recv_status(r->conn, chunk, cap, read_ahead ? 1 : 20);
        if (n == -2) {
            if (read_ahead) break;
            continue;
        }
        if (n < 0) return RADIO_RETRY;
        if (!n) {
            if (!r->http.ready || (r->http.length_known && r->http.body_left) ||
                r->http.meta_left) return RADIO_RETRY;
            r->ended = true;
            break;
        }
        r->last_data = to_ms_since_boot(get_absolute_time());
        for (int i = 0; i < n; ++i) {
            if (!r->http.ready) {
                int h = radio_header_byte(&r->http, chunk[i]);
                if (h < 0) return RADIO_BAD;
                if (h > 0) radio_screen(url, r, "Buffering");
            } else {
                int byte = radio_body_byte(&r->http, chunk[i]);
                if (byte < 0) return RADIO_BAD;
                if (byte > 0) {
                    m->input[(*used)++] = chunk[i];
                    r->last_audio = r->last_data;
                }
            }
        }
        if (r->http.ready && r->http.length_known && !r->http.body_left) {
            if (r->http.meta_left) return RADIO_BAD;
            r->ended = true;
        }
        if (read_ahead) break; // At most one receive per opportunistic call.
    }
    return RADIO_END;
}
static radio_result_t radio_attempt(radio_t *r, const radio_url_t *url,
                                    music_t *m, unsigned *frames) {
    uint32_t ip;
    unsigned used = 0, phase = 0, queued = 0, invalid = 0;
    bool stream_active = false;
    radio_result_t result = RADIO_RETRY;
    r->ended = false;
    memset(&r->http, 0, sizeof r->http);
    mp3dec_init(&m->decoder);
    radio_screen(url, r, "Connecting");
    if (!radio_control(r, url)) return RADIO_STOP;
    if (net_dns_resolve(url->host, &ip, 3000) < 0) return RADIO_RETRY;
    if (!radio_control(r, url)) return RADIO_STOP;
    r->conn = net_tcp_connect(ip, url->port, 3000);
    if (!r->conn) return RADIO_RETRY;
    char req[512];
    int len = snprintf(req, sizeof req,
        "GET %s HTTP/1.0\r\nHost: %s:%u\r\nConnection: close\r\n"
        "User-Agent: SatchelOS/5\r\nIcy-MetaData: 1\r\nAccept: audio/mpeg\r\n\r\n",
        url->path, url->host, (unsigned)url->port);
    if (len <= 0 || (size_t)len >= sizeof req) { result = RADIO_BAD; goto done; }
    if (net_tcp_send(r->conn, req, (size_t)len) != len) goto done;
    if (!audio_stream_start_sized(m->ring, m->capacity)) { result = RADIO_BAD; goto done; }
    stream_active = true;
    audio_stream_pause(true);
    r->last_data = r->last_audio = to_ms_since_boot(get_absolute_time());
    unsigned first = *frames;
    uint32_t last_ahead = r->last_data;
    const unsigned prefill = m->capacity * 15 / 16;
    while (radio_control(r, url)) {
        radio_result_t read = radio_fill(r, url, m, &used, false);
        if (read != RADIO_END) { result = read; goto done; }
        if (!used) {
            result = *frames != first ? RADIO_RETRY : RADIO_BAD;
            // Play short finite fixtures and drain queued samples before detaching.
            audio_stream_pause(false);
            while (!audio_stream_empty() && radio_control(r, url)) sleep_ms(1);
            goto done;
        }
        mp3dec_frame_info_t info = {0};
        int n = mp3dec_decode_frame(&m->decoder, m->input, (int)used, m->samples,
                                    &info, &m->scratchpad);
        if (info.frame_bytes <= 0 || (unsigned)info.frame_bytes > used) {
            result = *frames != first ? RADIO_RETRY : RADIO_BAD; goto done;
        }
        unsigned take = (unsigned)info.frame_bytes;
        // Retain a tail on unsynced data so a frame spanning reads is not lost.
        if (!n && take == used && !r->ended && used > 1536) take = used - 1536;
        used -= take;
        memmove(m->input, m->input + take, used);
        if (!n) {
            invalid += take;
            if (invalid > 65536) { result = RADIO_BAD; goto done; }
            continue;
        }
        if (info.layer != 3 || n > 1152 || info.channels < 1 || info.channels > 2 ||
            info.hz < 8000 || info.hz > 48000) { result = RADIO_BAD; goto done; }
        invalid = 0;
        if (*frames != UINT32_MAX) ++*frames;
        if (audio_stream_empty() && queued >= prefill) {
            audio_stream_pause(true);
            queued = 0;
        }
        for (int i = 0; i < n; ++i) {
            int16_t left = m->samples[i * info.channels];
            int16_t right = info.channels == 2 ? m->samples[i * 2 + 1] : left;
            phase += 16000;
            while (phase >= (unsigned)info.hz) {
                phase -= (unsigned)info.hz;
                audio_frame_t sample = {audio_pcm16(left, r->volume), audio_pcm16(right, r->volume)};
                while (!audio_stream_push(sample)) {
                    if (!radio_control(r, url)) { result = RADIO_STOP; goto done; }
                    uint32_t now = to_ms_since_boot(get_absolute_time());
                    if (now - last_ahead >= 8u) {
                        last_ahead = now;
                        if (!r->ended && used < sizeof m->input) {
                            radio_result_t ahead = radio_fill(r, url, m, &used, true);
                            if (ahead != RADIO_END) { result = ahead; goto done; }
                        } else if (!r->ended) {
                            // Keep ACKs and Wi-Fi timers serviced even if the
                            // compressed buffer is temporarily full.
                            net_poll();
                        }
                    }
                    sleep_ms(1);
                }
                if (queued < prefill && ++queued == prefill) {
                    radio_screen(url, r, "Live");
                    audio_stream_pause(false);
                }
            }
        }
    }
    result = RADIO_STOP;
done:
    if (stream_active) printf("radio: missing samples %lu\n", (unsigned long)audio_stream_stop());
    net_tcp_close(r->conn);
    r->conn = NULL;
    if (r->stop) result = RADIO_STOP;
    return result;
}

static const char *radio_stream(const char *arg) {
    radio_url_t url;
    if (!radio_url_parse(arg, &url)) {
        printf("Usage: radio http://HOST[:PORT]/MP3-STREAM\n"
               "Direct HTTP MP3 only; HTTPS, playlists and AAC are not supported yet.\n");
        return "Invalid HTTP MP3 URL";
    }
    if (!net_is_connected() && lib) {
        radio_status("Connecting WiFi","Saved network");
        net_app_wifi_autoconnect();
    }
    if (!net_is_connected()) { printf("radio: connect to WiFi first\n"); return "WiFi unavailable"; }
    radio_t *r = calloc(1, sizeof *r);
    // Prefer 1.5 seconds of PCM for Wi-Fi jitter, fall back on smaller heaps.
    music_t *m = r ? music_allocate(24576u) : NULL;
    if (r && !m) m = music_allocate(20480u);
    if (r && !m) m = music_allocate(STREAM_CAPACITY);
    if (!m || !r) {
        free(m); free(r);
        printf("radio: insufficient memory\n");
        return "Insufficient memory";
    }
    printf("radio: buffer capacity %u samples\n", m->capacity);
    bool old = ui_fullscreen();
    ui_set_fullscreen(true);
    if (!lib) ui_clear();
    r->volume = lib?lib->volume:100;
    unsigned frames = 0;
    radio_result_t result = RADIO_RETRY;
    unsigned failures = 0;
    while (failures < 3) {
        uint32_t start = to_ms_since_boot(get_absolute_time());
        result = radio_attempt(r, &url, m, &frames);
        if (result != RADIO_RETRY) break;
        if (to_ms_since_boot(get_absolute_time()) - start >= 30000) failures = 0;
        else if (++failures == 3) break;
        radio_screen(&url, r, "Reconnecting");
        for (unsigned wait = 0; wait < 100 && radio_control(r, &url); ++wait)
            sleep_ms(10);
        if (r->stop) { result = RADIO_STOP; break; }
    }
    if (!lib) ui_clear();
    ui_set_fullscreen(old);
    if (result == RADIO_BAD) printf("radio: unsupported or invalid MP3 stream\n");
    else if (result == RADIO_RETRY) printf("radio: stream unavailable or interrupted\n");
    else printf("radio: %s\n", result == RADIO_STOP ? "stopped" : "finished");
    printf("radio: %u decoded frames\n", frames);
    if(lib)lib->volume=r->volume;
    free(r);
    free(m);
    return result==RADIO_BAD?"Invalid MP3 stream":result==RADIO_RETRY?"Stream unavailable - retry":result==RADIO_STOP?"Stopped":"Finished";
}
void media_radio_play(const char *arg) {
    if(arg&&*arg){radio_stream(arg);return;}
    lib=calloc(1,sizeof *lib);
    if(!lib){printf("radio: insufficient memory\n");return;}
    bool loaded=radio_read("/RADIO.CFG",lib);
    if(!loaded)radio_factory(lib);
    bool old=ui_fullscreen(); ui_set_fullscreen(true);
    radio_face();radio_tune(loaded?"Standby":"Add station with A");
    for(;;){
        int c=radio_key(); if(c==27||c==3||c=='q'||c=='Q')break;
        if(c==0xB6||c==0xB5||c=='h')lib->selected=(lib->selected+lib->count)%(lib->count+1);
        else if(c==0xB7||c==0xB4||c=='l')lib->selected=(lib->selected+1)%(lib->count+1);
        else if((c=='+'||c=='=')&&lib->volume<=90)lib->volume+=10;
        else if(c=='-'&&lib->volume>=10)lib->volume-=10;
        else if(c=='p'||c=='P'){radio_list();continue;}
        else if(c=='a'||c=='A'){radio_edit(true);continue;}
        else if(c=='e'||c=='E'){radio_edit(false);continue;}
        else if(c=='d'||c=='D'){
            if(lib->selected==lib->count||!radio_confirm("Delete station?")){radio_tune("Cancelled");continue;}
            memmove(lib->station+lib->selected,lib->station+lib->selected+1,(lib->count-lib->selected-1)*sizeof *lib->station);lib->count--;
        }else if(c=='f'||c=='F'){
            if(lib->selected<lib->count)lib->station[lib->selected].favorite=!lib->station[lib->selected].favorite;
        }else if(c=='r'||c=='R'){
            if(!radio_confirm("Clear station library?")){radio_tune("Cancelled");continue;}radio_factory(lib);
        }else if(c=='i'||c=='I'){
            if(!radio_confirm("Replace from RADIO.IMP?")){radio_tune("Cancelled");continue;}
            radio_library_t *candidate=malloc(sizeof *candidate);
            const char *msg="Invalid or missing RADIO.IMP";
            if(candidate&&radio_read("/RADIO.IMP",candidate)){
                if(radio_write("/RADIO.CFG",candidate)){*lib=*candidate;msg="Imported";}else msg="SD write failed";
            }free(candidate);radio_tune(msg);continue;
        }else if(c=='x'||c=='X'){radio_tune(radio_write("/RADIO.EXP",lib)?"Exported RADIO.EXP":"SD write failed");continue;}
        else if(c==13||c==10||c==' '){
            const char *msg;
            if(lib->selected==lib->count){
                fat_file_t f; music_t *m=NULL;
                if(fat_open("/MUSIC/RADIO.MP3",&f)!=FAT_OK)msg="Demo file missing";
                else if(!(m=music_allocate(STREAM_CAPACITY)))msg="Insufficient memory";
                else {radio_status("Offline demo","Space pause / Esc stop");exit_requested=audio_active=false;local_mp3=true;local_volume=lib->volume;
                    bool ok=music(&f,m);if(audio_active)audio_stream_stop();lib->volume=local_volume;free(m);msg=exit_requested?"Demo stopped":ok?"Demo finished":"Demo invalid";printf("radio: %s\n",msg);}
                radio_face();
            }else msg=radio_stream(lib->station[lib->selected].url);
            radio_tune(radio_write("/RADIO.CFG",lib)?msg:"SD write failed");continue;
        }else continue;
        radio_tune(radio_write("/RADIO.CFG",lib)?"Standby":"SD write failed");
    }
    free(lib);lib=NULL;ui_clear();ui_set_fullscreen(old);
}
#endif

typedef struct {
    fat_file_t *file;
    uint32_t left;
    uint32_t pool[1152];
    JDEC jpeg;
    uint8_t band[16][480];
    uint16_t first_y;
    uint8_t cache[8192];
    uint32_t pos, valid;
} video_t;
static uint32_t remaining(video_t *v) {
    return (v->file->size - v->file->cur_offset) + (v->valid - v->pos);
}
static bool video_read(video_t *v, uint8_t *out, uint32_t len) {
    while (len) {
        if (v->pos == v->valid) {
            uint32_t n = remaining(v);
            if (n > sizeof v->cache) n = sizeof v->cache;
            if (!n || fat_read(v->file, v->cache, n) != (int32_t)n) return false;
            v->pos = 0;
            v->valid = n;
        }
        uint32_t chunk = v->valid - v->pos;
        if (chunk > len) chunk = len;
        if (out) {
            memcpy(out, v->cache + v->pos, chunk);
            out += chunk;
        }
        v->pos += chunk;
        len -= chunk;
    }
    return true;
}
static size_t input(JDEC *j, uint8_t *out, size_t len) {
    video_t *v = j->device;
    if (len > v->left) len = v->left;
    if (!video_read(v, out, len)) return 0;
    v->left -= len;
    return len;
}
static void band_row(uint16_t y, uint8_t *out, void *ctx) {
    video_t *v = ctx;
    memcpy(out, v->band[y - v->first_y], 480);
}
static int tile(JDEC *j, void *pixels, JRECT *r) {
    video_t *v = j->device;
    if (r->right >= 160 || r->bottom >= 120 || r->left > r->right || r->top > r->bottom ||
        r->bottom - r->top >= 16)
        return 0;
    unsigned w = r->right - r->left + 1;
    for (unsigned y = 0; y <= (unsigned)(r->bottom - r->top); y++)
        memcpy(v->band[y] + 3 * r->left, (uint8_t *)pixels + 3 * w * y, 3 * w);
    if (r->right == 159) {
        v->first_y = 60 + r->top;
        lcd_blit_region(80, v->first_y, 160, r->bottom - r->top + 1, band_row, v);
    }
    return 1;
}
static bool movie(fat_file_t *file, video_t *v) {
    v->file = file;
    unsigned frames = 0, late = 0;
    uint32_t worst = 0;
    if (!control() || !file->size) return false;
    uint32_t preload = file->size < sizeof v->cache ? file->size : sizeof v->cache;
    if (fat_read(file, v->cache, preload) != (int32_t)preload) return false;
    v->valid = preload;
    while (remaining(v) && control()) {
        uint32_t start = to_ms_since_boot(get_absolute_time());
        uint8_t hdr[4];
        if (!video_read(v, hdr, 4) || hdr[2] || hdr[3]) return false;
        v->left = hdr[0] + 256u * hdr[1];
        if (!v->left || v->left > remaining(v)) return false;
        JDEC *j = &v->jpeg;
        if (jd_prepare(j, input, v->pool, sizeof v->pool, v) != JDR_OK || j->width != 160 ||
            j->height != 120 || jd_decomp(j, tile, 0) != JDR_OK)
            return false;
        if (v->left && input(j, NULL, v->left) == 0) return false;
        ++frames;
        uint32_t elapsed = to_ms_since_boot(get_absolute_time()) - start;
        if (elapsed > worst) worst = elapsed;
        if (elapsed > 100) ++late;
        while (to_ms_since_boot(get_absolute_time()) - start < 100 && control())
            sleep_ms(1);
    }
    printf("Frames %u late %u max %lu ms\n", frames, late, (unsigned long)worst);
    return frames != 0;
}
void media_play(fat_file_t *file, bool mp3) {
    void *work = mp3 ? (void *)music_allocate(STREAM_CAPACITY) : calloc(1, sizeof(video_t));
    if (!work) {
        ui_error("media", "Insufficient memory");
        return;
    }
    exit_requested = audio_active = false;
    local_mp3 = mp3; local_volume = 100;
    bool old = ui_fullscreen();
    ui_set_fullscreen(true);
    ui_clear();
    ui_header("Satchel Media", mp3 ? "MP3" : "MJPEG");
    media_controls(false);
    bool ok = mp3 ? music(file, work) : movie(file, work);
    if (audio_active) printf("Missing samples %lu\n", (unsigned long)audio_stream_stop());
    free(work);
    ui_clear();
    ui_set_fullscreen(old);
    if (!ok && !exit_requested) ui_error("media", "Check SD or file format");
}
