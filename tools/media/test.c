// SPDX-License-Identifier: GPL-3.0-only
#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include "fat.h"
#define SATCHEL_MEDIA
#include "audio.h"
#undef SATCHEL_MEDIA
static FILE *fp;
static unsigned pixels, samples, errors, ticks, calls;
static bool fail, stop;
static int input_key=-1;
static unsigned peak;
static unsigned spi_start, spi_end;
static void sd_media_fast_begin(void) { ++spi_start; }
static void sd_media_fast_end(void) { ++spi_end; }
#define time_us_32() (ticks * 1000u)
#define LCD_RGB(r,g,b) ((uint32_t)((r)<<16 | (g)<<8 | (b)))
#define lcd_draw_str(x,y,s,fg,bg) ((void)0)
#define lcd_fill_rect(x,y,w,h,c) ((void)0)
#define lcd_draw_rect(x,y,w,h,c) ((void)0)
fat_result_t fat_ls_ex(const char *path, fat_ls_ex_cb cb, void *ctx) {
    (void)path; (void)cb; (void)ctx; return FAT_OK;
}
fat_result_t fat_open(const char *path, fat_file_t *f) {
    (void)path; (void)f; return FAT_ERR_IO;
}

#define watchdog_update() ((void)0)
#define sleep_ms(n) (ticks += (n))
#define to_ms_since_boot(x) ticks
#define ui_header(a, b) ((void)0)
#define ui_footer(a) ((void)0)
#define ui_clear() ((void)0)
#define ui_fullscreen() false
#define ui_set_fullscreen(a) ((void)(a))
#define ui_error(a, b) (++errors)
#define audio_stream_start(a) true
#define audio_stream_pause(a) ((void)0)
#define audio_stream_empty() true
#define audio_stream_stop() 0
#define kbd_getc() (-1)
static int getchar_timeout_us(int t) {
    int ch=input_key; input_key=-1;
    return stop ? 27 : ch;
}
bool audio_stream_push(audio_frame_t frame) {
    uint8_t value = frame.left;
    samples++;
    unsigned amplitude=value>128 ? value-128 : 128-value;
    if (amplitude>peak) peak=amplitude;
    return true;
}
static void lcd_blit_row(unsigned x, unsigned y, unsigned n, const uint8_t *rgb) {
    assert(x >= 80 && x + n <= 240 && y >= 60 && y < 180);
    pixels += n;
    volatile uint8_t last = rgb[n * 3 - 1];
    (void)last;
}
int32_t fat_read(fat_file_t *f, void *buf, uint32_t n) {
    if (fail && ++calls >= 1) return -1;
    if (n > f->size - f->cur_offset) return -1;
    int32_t count = (int32_t)fread(buf, 1, n, fp);
    f->cur_offset += count;
    return count;
}
static void lcd_blit_region(unsigned x, unsigned y, unsigned w, unsigned h,
                            void (*row)(uint16_t, uint8_t *, void *), void *ctx) {
    uint8_t buffer[480];
    for (unsigned i = 0; i < h; i++) {
        row(y + i, buffer, ctx);
        lcd_blit_row(x, y + i, w, buffer);
    }
}
#define MEDIA_TEST
#include "player.c"
int main(int argc, char **argv) {
    assert(argc == 3);
    for (int i = 1; i <= 2; i++) {
        fp = fopen(argv[i], "rb");
        assert(fp);
        fseek(fp, 0, SEEK_END);
        uint32_t n = ftell(fp);
        for (int j = 0; j < 4; j++) {
            rewind(fp);
            fail = j == 2;
            stop = j == 3;
            calls = errors = pixels = samples = ticks = 0;
            fat_file_t f = {.size = j == 1 ? 3 : n};
            media_play(&f, i == 1);
            assert(spi_start == spi_end);
            assert(errors == (j == 1 || j == 2));
            if (!j && i == 1) assert(samples >= 15000 && samples <= 18000);
            if (!j && i == 2) assert(pixels == 160 * 120 * 10);
            if (stop) assert(!f.cur_offset);
        }
        if (i == 1) {
            unsigned levels[3];
            for (unsigned k=0;k<3;k++) {
                rewind(fp);
                fail=stop=exit_requested=audio_active=false;
                local_mp3=true; local_volume=100;
                for (unsigned step=0;step<k*5;step++) {
                    input_key='-'; assert(control());
                }
                assert(local_volume==100-k*50);
                peak=0; samples=0;
                music_t *m=calloc(1,sizeof *m);
                assert(m);
                fat_file_t f={.size=n};
                assert(music(&f,m)); free(m);
                levels[k]=peak;
            }
            assert(levels[0]>levels[1] && levels[1]>0 && levels[2]==0);
            for (int step=0;step<12;step++) { input_key='+'; assert(control()); }
            assert(local_volume==100);
            assert(spi_start == spi_end && spi_start >= 7);
            puts("PASS scoped SD fast transport cleanup on normal, corrupt, read failure and cancel paths");
            puts("PASS MP3 live controls and actual decoded-sample attenuation");
        }
        fclose(fp);
    }
    puts("PASS audio, video, truncated input, read failure and cancellation");
}
