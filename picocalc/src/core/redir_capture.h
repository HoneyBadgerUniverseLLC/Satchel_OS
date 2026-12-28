#ifndef REDIR_CAPTURE_H
#define REDIR_CAPTURE_H
#include <stdbool.h>
#include <stddef.h>
typedef struct {
    char *buf;
    size_t pos, cap;
    bool overflow, active;
} redir_capture_t;
void redir_capture_begin(redir_capture_t *r, char *buf, size_t cap);
void redir_capture_char(redir_capture_t *r, char c);
#endif
