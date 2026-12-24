/* Private implementation shared with the host regression test.
 * Include after the console, keypad and watchdog declarations.
 */
#pragma once

static int _net_readline(const char *prompt, char *buf, int cap, bool hide) {
    sys_print(prompt);
    int idx = 0;
    bool overflow = false;
    /* Read through the terminator even at capacity. Otherwise the next
     * prompt consumes the previous line's Enter or excess characters. */
    for (;;) {
        watchdog_update();
        /* Accept the USB console as well as the keypad so credentials can be
         * pasted from a terminal when the keypad layout is in doubt. Edits are
         * still echoed as '*' with hide=true. */
        int ch = getchar_timeout_us(0);
        if (ch < 0) ch = kbd_getc();
        if (ch < 0) { sleep_ms(5); continue; }
        if (ch == '\r' || ch == '\n') break;
        if (ch == 8 || ch == 127) {
            if (!overflow && idx > 0) { idx--; sys_putchar(8); sys_putchar(' '); sys_putchar(8); }
            continue;
        }
        if (ch == 0x03) return -1; /* Ctrl+C */
        if (overflow || idx >= cap - 1) {
            overflow = true;
            continue;
        }
        buf[idx++] = (char)ch;
        sys_putchar(hide ? '*' : (char)ch);
    }
    buf[idx] = '\0';
    sys_putchar('\n');
    if (overflow) {
        sys_print("Input too long; retry the command.\n");
        return -1;
    }
    return idx;
}

static int _net_password_read(char *buf, int cap, void (*draw)(const char *, bool, bool)) {
    int idx = 0;
    bool visible = false, overflow = false;
    buf[0] = 0;
    draw(buf, false, true);
    for (;;) {
        watchdog_update();
        int ch = getchar_timeout_us(0);
        if (ch < 0) ch = kbd_getc();
        if (ch < 0) { sleep_ms(5); continue; }
        if (ch == 27 || ch == 3) { idx = -1; break; }
        if (ch == '\r' || ch == '\n') break;
        if (ch == 0x14) visible = !visible;
        else if (ch == 8 || ch == 127) {
            if (!overflow && idx) buf[--idx] = 0;
        } else if (ch >= 32 && ch <= 126) {
            if (idx >= cap - 1) overflow = true;
            if (!overflow) { buf[idx++] = (char)ch; buf[idx] = 0; }
        } else continue;
        draw(buf, visible, false);
    }
    draw("", false, false);
    if (overflow || idx < 0) {
        for (int i = 0; i < cap; ++i) buf[i] = 0;
        return -1;
    }
    return idx;
}
