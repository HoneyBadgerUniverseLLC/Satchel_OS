/* Exercise the actual firmware prompt reader with mocked console and keypad. */
#include "test_util.h"

#include <assert.h>
#include <stdbool.h>

static const char *input;
static char output[512];
static size_t output_len;
static bool use_keypad;

static void sys_putchar(char c) {
    assert(output_len + 1 < sizeof output);
    output[output_len++] = c;
    output[output_len] = 0;
}
static void sys_print(const char *s) {
    while (*s)
        sys_putchar(*s++);
}
static void watchdog_update(void) {}
static int read_byte(void) {
    assert(*input);
    return (unsigned char)*input++;
}
static int getchar_timeout_us(int us) {
    (void)us;
    return use_keypad ? -1 : read_byte();
}
static int kbd_getc(void) {
    return use_keypad ? read_byte() : -1;
}
static void sleep_ms(int ms) {
    (void)ms;
}

#include "net_readline_impl.h"

static void reset(const char *s, bool keypad) {
    input = s;
    output_len = 0;
    output[0] = 0;
    use_keypad = keypad;
}

static bool password_visible, password_hidden, password_erased;
static void password_draw(const char *value, bool visible, bool initial) {
    if (initial) {
        password_visible = password_hidden = password_erased = false;
        CHECK(!visible);
    }
    if (visible && !strcmp(value, "abc")) password_visible = true;
    if (!visible && !strcmp(value, "abc")) password_hidden = true;
    if (!initial && !visible && !*value) password_erased = true;
}
#include "core/ntp_reply.h"
void test_net_readline(void) {
    uint8_t reply[48] = {0x24, 1}, token[8] = {42};
    reply[24] = 42;
    reply[40] = 0xed;
    CHECK(ntp_reply_seconds(reply, 48, token) > 0);
    CHECK(!ntp_reply_seconds(reply, 47, token));
    reply[24] = 0;
    CHECK(!ntp_reply_seconds(reply, 48, token));
    reply[24] = 42;
    reply[1] = 0;
    CHECK(!ntp_reply_seconds(reply, 48, token));
    reply[1] = 16;
    CHECK(!ntp_reply_seconds(reply, 48, token));
    reply[1] = 1;
    reply[0] = 0xe4;
    CHECK(!ntp_reply_seconds(reply, 48, token));
    reply[0] = 0x23;
    CHECK(!ntp_reply_seconds(reply, 48, token));
    char b[5];
    reset("abc\024\024\n", true);
    CHECK_EQ(_net_password_read(b, sizeof b, password_draw), 3);
    CHECK_STR_EQ(b, "abc");
    CHECK(password_visible && password_hidden && password_erased);
    CHECK_EQ(output_len, 0);
    reset("abc\024\033", false);
    CHECK_EQ(_net_password_read(b, sizeof b, password_draw), -1);
    CHECK(!*b && password_erased && output_len == 0);
    reset("abcde\n", false);
    CHECK_EQ(_net_password_read(b, sizeof b, password_draw), -1);
    CHECK(!*b && output_len == 0);
    reset("abcd\nxy\n", false);
    CHECK_EQ(_net_readline("SSID: ", b, sizeof b, false), 4);
    CHECK_STR_EQ(b, "abcd");
    CHECK_EQ(_net_readline("Password: ", b, sizeof b, true), 2);
    CHECK_STR_EQ(b, "xy");
    CHECK(strstr(output, "Password: **\n") != NULL);
    CHECK(strstr(output, "xy") == NULL);

    reset("abcde\nnext\n", false);
    CHECK_EQ(_net_readline("SSID: ", b, sizeof b, false), -1);
    CHECK(strstr(output, "Input too long") != NULL);
    CHECK_EQ(_net_readline("Next: ", b, sizeof b, false), 4);
    CHECK_STR_EQ(b, "next");

    reset("ab\bcd\r", true);
    CHECK_EQ(_net_readline("Edit: ", b, sizeof b, false), 3);
    CHECK_STR_EQ(b, "acd");

    reset("a\003", false);
    CHECK_EQ(_net_readline("Cancel: ", b, sizeof b, true), -1);

    reset("\n", true);
    CHECK_EQ(_net_readline("Empty: ", b, sizeof b, true), 0);
    CHECK_STR_EQ(b, "");

    reset("abcdX\n", false);
    CHECK_EQ(_net_readline("Password: ", b, sizeof b, true), -1);
    CHECK(strstr(output, "abcdX") == NULL);
    CHECK(strstr(output, "****") != NULL);
}
