/* SPDX-License-Identifier: GPL-3.0-only
 * SPDX-FileCopyrightText: 2027 Honey Badger Universe LLC */
#include "mapp.h"
static const char *const front[]={"What does CPU stand for?","What is hexadecimal base?","How many bits in a byte?","What does RAM lose when power is off?","What does an SPDX identifier describe?"};
static const char *const back[]={"Central Processing Unit.","Base 16; digits 0-9 and A-F.","Eight bits.","Its volatile contents.","The software license or expression."};
static void say(const mapp_api_t*a,const char*s){a->display_print(s);}
int32_t mapp_main(const mapp_api_t*a,int32_t argc,char**argv){(void)argc;(void)argv;if(!a||a->version<1||a->size<offsetof(mapp_api_t,capabilities)||!a->display_clear||!a->display_print||!a->keyboard_read)return -1;unsigned i=0;int shown=0;for(;;){a->display_clear();say(a,"FLASH CARDS / Computing basics\n\nCard ");char n[4]={(char)('1'+i),'/', '5',0};say(a,n);say(a,"\n\n");say(a,shown?back[i]:front[i]);say(a,"\n\nSpace flip  N next  P previous\nQ exit\n");int k=a->keyboard_read();if(k=='q'||k=='Q'||k==27)return 0;if(k==' '||k=='f'||k=='F')shown=!shown;else if(k=='n'||k=='N'){i=i==4?0:i+1;shown=0;}else if(k=='p'||k=='P'){i=i==0?4:i-1;shown=0;}}}
