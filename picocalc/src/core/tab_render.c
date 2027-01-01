#include "tab_render.h"
#include <ctype.h>
size_t tab_render(char *out,size_t cap,const char *base,const char *match,bool directory){
    if(!out||!cap)return 0;
    size_t pos=0;
    if(cap==1){out[0]=0;return 0;}
    while(*base&&pos<cap-2)out[pos++]=*base++;
    while(*match&&pos<cap-2)out[pos++]=(char)tolower((unsigned char)*match++);
    out[pos++]=directory?'/':' ';out[pos]=0;return pos;
}
