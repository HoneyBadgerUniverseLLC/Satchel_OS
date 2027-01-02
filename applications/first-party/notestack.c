/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"
static char note[512];
static void say(const mapp_api_t*a,const char*s){a->display_print(s);}
static unsigned len(const char*s){unsigned n=0;while(s[n])n++;return n;}
int32_t mapp_main(const mapp_api_t*a,int32_t argc,char**argv){(void)argc;(void)argv;if(!a||a->version<1||a->size<offsetof(mapp_api_t,capabilities)||!a->display_clear||!a->display_print||!a->keyboard_read||!a->keyboard_read_line)return -1;for(;;){a->display_clear();say(a,"NOTESTACK / Session notes\n\n1 New note\n2 View current note\n3 Clear current note\nQ Exit\n");int k=a->keyboard_read();if(k=='q'||k=='Q'||k==27)return 0;if(k=='1'){char line[128];say(a,"Enter lines; blank line finishes.\n");while(len(note)<sizeof(note)-130){if(a->keyboard_read_line("",line,sizeof(line))<0||!line[0])break;unsigned n=len(note);for(unsigned i=0;line[i]&&n<sizeof(note)-2;i++)note[n++]=line[i];note[n++]='\n';note[n]=0;} }else if(k=='2'){a->display_clear();say(a,note[0]?note:"No notes yet.\n");say(a,"\nPress any key.");(void)a->keyboard_read();}else if(k=='3'){note[0]=0;}}}
