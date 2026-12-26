// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "apps/native_file_apps.h"
#include "fat.h"
#include "metrics.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const mapp_api_t *real_api;
static const char *keys, *needle;
static const char *const *lines;
static unsigned line_count, line_index;
static bool seen, script_error;

static void scripted_print(const char *s) {
    if (needle && strstr(s,needle)) seen=true;
    real_api->display_print(s);
}
static int32_t scripted_key(void) {
    metrics_heap_sample();
    if (!*keys) { script_error=true; return 'q'; }
    return (unsigned char)*keys++;
}
static int32_t scripted_line(const char *prompt,char *buf,uint32_t cap) {
    real_api->display_print(prompt);
    if (line_index>=line_count) { script_error=true; return -1; }
    const char *s=lines[line_index++];
    if (strlen(s)>=cap) { script_error=true; return -1; }
    strcpy(buf,s);
    return (int32_t)strlen(s);
}
static bool run_ui(const mapp_api_t *a,char *left,char *right,const char *sequence,
                   const char *first,const char *second,const char *expect) {
    const char *inputs[]={first,second};
    real_api=a; keys=sequence; lines=inputs; line_index=0;
    line_count=second?2u:first?1u:0u;
    needle=expect; seen=false; script_error=false;
    mapp_api_t scripted=*a;
    scripted.keyboard_read=scripted_key;
    scripted.keyboard_read_line=scripted_line;
    scripted.display_print=scripted_print;
    char *argv[]={left,right};
    satchel_commander_main(&scripted,2,argv);
    return !script_error && !*keys && line_index==line_count && (!expect||seen);
}
static void say(const mapp_api_t *a,const char *phase,bool ok) {
    char b[100]; snprintf(b,sizeof b,"FILEQA %s %s\n",phase,ok?"PASS":"FAIL");
    a->display_print(b);
}
static uint8_t pattern(unsigned kind,uint32_t n) {
    if (kind!='R') return (uint8_t)kind;
    uint32_t x=n*0x9e3779b9u; x^=x>>16; x*=0x85ebca6bu;
    return (uint8_t)(x>>24);
}
static bool io_file(const mapp_api_t *a,const char *path,uint32_t size,unsigned kind,bool write,bool report) {
    uint8_t *b=malloc(4096);
    if (!b) return false;
    fat_file_t f;
    bool ok=write || (fat_open(path,&f)==FAT_OK && f.size==size);
    uint32_t start=a->timer_millis();
    for(uint32_t pos=0;ok&&pos<size;) {
        uint32_t n=size-pos; if(n>4096)n=4096;
        if(write) {
            for(uint32_t i=0;i<n;i++) b[i]=pattern(kind,pos+i);
            ok=(pos?fat_append(path,b,n):fat_create(path,b,n))==FAT_OK;
        } else {
            ok=fat_read(&f,b,n)==(int32_t)n;
            for(uint32_t i=0;ok&&i<n;i++) ok=b[i]==pattern(kind,pos+i);
        }
        pos+=n; a->yield();
        int k=a->keyboard_try_read();
        if(k=='q'||k=='Q'||k==27||k==3) ok=false;
    }
    uint32_t ms=a->timer_millis()-start;
    free(b);
    if(report) {
        char msg[128];
        snprintf(msg,sizeof msg,"FILEQA SD %s %lu bytes %lu ms %lu KiB/s %s\n",
          write?"WRITE":"READ",(unsigned long)size,(unsigned long)ms,
          (unsigned long)((uint64_t)size*1000u/((uint64_t)(ms?ms:1u)*1024u)),ok?"PASS":"FAIL");
        a->display_print(msg);
    }
    return ok;
}
static bool memory(const mapp_api_t *a,const char *phase,const runtime_metrics_t *base) {
    runtime_metrics_t m; metrics_heap_sample(); metrics_snapshot(&m);
    char b[190]; snprintf(b,sizeof b,
      "FILEQA MEM %s used=%lu free=%lu min=%lu stack=%lu/%lu handles=%lu/%lu\n",phase,
      (unsigned long)m.heap_used_bytes,(unsigned long)m.heap_free_bytes,
      (unsigned long)m.heap_min_free_bytes,(unsigned long)m.stack_high_water_bytes,
      (unsigned long)m.stack_total_bytes,(unsigned long)m.sys_open_handles,(unsigned long)m.mapp_open_handles);
    a->display_print(b);
    return !base || (m.sys_open_handles==base->sys_open_handles &&
      m.mapp_open_handles==base->mapp_open_handles && m.heap_free_bytes+2048u>=base->heap_free_bytes &&
      m.heap_min_free_bytes>=4096u && m.stack_high_water_bytes<=m.stack_total_bytes);
}
static void join(char *out,const char *parent,const char *name) {
    snprintf(out,128,"%s/%s",parent,name);
}
void native_fileqa_run(const mapp_api_t *a,const char *arg) {
    char root[12],src[128],dst[128],p[128];
    while(*arg==' ')arg++;
    size_t n=strlen(arg);
    if(n<5||n>9||strncmp(arg,"/QA6",4)) goto usage;
    for(size_t i=4;i<n;i++) if(!((arg[i]>='A'&&arg[i]<='Z')||(arg[i]>='0'&&arg[i]<='9'))) goto usage;
    strcpy(root,arg);
    if(fat_mkdir(root)!=FAT_OK) { a->display_print("FILEQA refused: root exists or SD unavailable.\n"); return; }
    join(src,root,"SRC"); join(dst,root,"DST");
    if(fat_mkdir(src)!=FAT_OK||fat_mkdir(dst)!=FAT_OK) goto fail;
    join(p,src,"TREE"); if(fat_mkdir(p)!=FAT_OK)goto fail;
    join(p,src,"TREE/EMPTY"); if(fat_mkdir(p)!=FAT_OK)goto fail;
    runtime_metrics_t base;
    metrics_heap_sample(); metrics_snapshot(&base); memory(a,"baseline",NULL);
    join(p,src,"A.TXT"); if(!io_file(a,p,12288,'A',true,false))goto fail;
    join(p,src,"B.TXT"); if(!io_file(a,p,4096,'B',true,false))goto fail;
    join(p,src,"TREE/NOTE.TXT"); if(!io_file(a,p,1024,'N',true,false))goto fail;
    join(p,src,"B.BIN");
    if(!io_file(a,p,262144,'R',true,true)||!io_file(a,p,262144,'R',false,true))goto fail;
    bool ok=run_ui(a,src,dst,"f j cyxq","*.TXT",NULL,"item(s) verified.");
    join(p,dst,"A.TXT"); ok=ok&&io_file(a,p,12288,'A',false,false);
    join(p,dst,"B.TXT"); ok=ok&&io_file(a,p,4096,'B',false,false);
    say(a,"multi-copy",ok); if(!ok||!memory(a,"copy",&base))goto fail;
    ok=run_ui(a,src,dst,"fmyxq","TREE",NULL,"item(s) verified.");
    join(p,src,"TREE"); ok=ok&&fat_is_dir(p)==FAT_ERR_NOTFOUND;
    join(p,dst,"TREE/NOTE.TXT"); ok=ok&&io_file(a,p,1024,'N',false,false);
    join(p,dst,"TREE/EMPTY"); ok=ok&&fat_is_dir(p)==FAT_OK;
    say(a,"recursive-move",ok); if(!ok||!memory(a,"move",&base))goto fail;
    ok=run_ui(a,dst,src,"s\rq","NOTE",NULL,"Search: 1 results");
    say(a,"recursive-search",ok); if(!ok)goto fail;
    ok=run_ui(a,src,dst,"f j zyxq","*.TXT","BATCH.ZIP","CRC readback verified.");
    say(a,"multi-zip",ok); if(!ok||!memory(a,"pack",&base))goto fail;
    ok=run_ui(a,dst,src,"f\rxyxqq","BATCH.ZIP","SELECT","CRC readback verified.");
    join(p,src,"SELECT/A.TXT"); ok=ok&&io_file(a,p,12288,'A',false,false);
    fat_file_t f; join(p,src,"SELECT/B.TXT"); ok=ok&&fat_open(p,&f)==FAT_ERR_NOTFOUND;
    say(a,"selective-extract",ok); if(!ok||!memory(a,"select",&base))goto fail;
    ok=run_ui(a,src,dst,"fzyxq","B.BIN","LARGE.ZIP","CRC readback verified.");
    say(a,"large-zip",ok); if(!ok||!memory(a,"large-pack",&base))goto fail;
    ok=run_ui(a,dst,src,"f\rayxqq","LARGE.ZIP","LARGE","CRC readback verified.");
    join(p,src,"LARGE/B.BIN"); ok=ok&&io_file(a,p,262144,'R',false,false);
    say(a,"large-extract",ok); if(!ok||!memory(a,"large-extract",&base))goto fail;
    ok=run_ui(a,dst,src,"fzyxq","TREE","TREE.ZIP","CRC readback verified.");
    ok=ok&&run_ui(a,src,dst,"f\rayxqq","TREE.ZIP","RESTORE","CRC readback verified.");
    join(p,dst,"RESTORE/TREE/NOTE.TXT");ok=ok&&io_file(a,p,1024,'N',false,false);
    join(p,dst,"RESTORE/TREE/EMPTY");ok=ok&&fat_is_dir(p)==FAT_OK;
    say(a,"recursive-zip",ok);if(!ok||!memory(a,"tree",&base))goto fail;
    ok=run_ui(a,dst,src,"f\rxyxqq","BATCH.ZIP","SELECT","Cannot create new directory.");
    join(p,src,"SELECT/A.TXT");ok=ok&&io_file(a,p,12288,'A',false,false);
    say(a,"collision-refusal",ok);if(!ok||!memory(a,"final",&base))goto fail;
    a->display_print("FILEQA PASS; scratch retained at ");a->display_print(root);a->display_print("\n");return;
fail:
    a->display_print("FILEQA FAIL; scratch retained at ");a->display_print(root);a->display_print("\n");return;
usage:
    a->display_print("Usage: fileqa /QA6XXXX (new uppercase scratch directory)\n");
}

