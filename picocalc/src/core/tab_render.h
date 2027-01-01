#ifndef TAB_RENDER_H
#define TAB_RENDER_H
#include <stddef.h>
#include <stdbool.h>
size_t tab_render(char *out,size_t cap,const char *base,const char *match,bool directory);
#endif
