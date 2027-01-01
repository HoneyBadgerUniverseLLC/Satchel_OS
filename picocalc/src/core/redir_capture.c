#include "core/redir_capture.h"
void redir_capture_begin(redir_capture_t *r, char *buf, size_t cap) {
    *r = (redir_capture_t){.buf=buf,.cap=cap,.active=true};
    if (buf && cap) buf[0]='\0';
}
void redir_capture_char(redir_capture_t *r, char c) {
    if (!r->active) return;
    if (r->buf && r->cap && r->pos < r->cap-1) {
        r->buf[r->pos++]=c;
        r->buf[r->pos]='\0';
    } else r->overflow=true;
}
