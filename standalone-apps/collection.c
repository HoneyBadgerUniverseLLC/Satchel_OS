// SPDX-License-Identifier: GPL-3.0-only
// SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC
#include "mapp.h"

#ifndef APP_KIND
#error Define APP_KIND
#endif
static inline void out(const mapp_api_t *a, const char *s) {
  a->display_print(s);
}
static inline int quit(int k) {
  return k == 'q' || k == 'Q' || k == 27 || k == 3;
}
static inline uint32_t divmod(uint32_t n, uint32_t d, uint32_t *rem) {
  uint32_t q = 0, r = 0;
  for (int i = 31; i >= 0; i--) {
    r = (r << 1) | ((n >> (unsigned)i) & 1u);
    if (r >= d) {
      r -= d;
      q |= 1u << (unsigned)i;
    }
  }
  if (rem)
    *rem = r;
  return q;
}
static inline void number(const mapp_api_t *a, uint32_t v, unsigned b) {
  char buf[33];
  unsigned p = 32;
  buf[p] = 0;
  do {
    uint32_t r;
    v = divmod(v, b, &r);
    buf[--p] = (char)(r < 10u ? '0' + r : 'A' + r - 10u);
  } while (v);
  out(a, buf + p);
}
static inline bool parse(const char *s, unsigned base, uint32_t max,
                         uint32_t *v) {
  uint32_t n = 0;
  unsigned cnt = 0;
  for (; *s; s++) {
    unsigned digit;
    if (*s >= '0' && *s <= '9')
      digit = (unsigned)(*s - '0');
    else if (*s >= 'a' && *s <= 'f')
      digit = (unsigned)(*s - 'a' + 10);
    else if (*s >= 'A' && *s <= 'F')
      digit = (unsigned)(*s - 'A' + 10);
    else
      return false;
    if (digit >= base || digit > max || n > divmod(max - digit, base, 0))
      return false;
    n = n * base + digit;
    cnt++;
  }
  if (!cnt)
    return false;
  *v = n;
  return true;
}
static inline bool input(const mapp_api_t *a, const char *q, char b[40]) {
  b[0] = 0;
  b[39] = 0;
  int32_t n = a->keyboard_read_line(q, b, 40);
  b[39] = 0;
  return n > 0 && n < 39;
}
static inline void header(const mapp_api_t *a, const char *title) {
  a->display_clear();
  a->display_set_color(0x80D6A0, 0x101820);
  out(a, title);
  out(a, "\n");
  a->display_set_color(0xF0E9D6, 0x101820);
}
static inline void waitkey(const mapp_api_t *a) {
  out(a, "\nAny key: menu\n");
  (void)a->keyboard_read();
}
static inline void fixed(const mapp_api_t *a, uint32_t n) {
  uint32_t r;
  number(a, divmod(n, 1000, &r), 10);
  out(a, ".");
  if (r < 100)
    out(a, "0");
  if (r < 10)
    out(a, "0");
  number(a, r, 10);
}
static inline bool ready(const mapp_api_t *a, uint32_t cap) {
  return a && a->version >= 2 && a->size >= sizeof(*a) && a->capabilities &&
         (a->capabilities() & cap) == cap && a->display_clear &&
         a->display_print && a->display_set_color && a->keyboard_read &&
         a->keyboard_read_line;
}
#if APP_KIND == 1
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS))
    return -1;
  for (;;) {
    header(a, "RADIX LAB / 32-bit unsigned");
    out(a, "D decimal  H hexadecimal\nB binary   Q exit\n");
    int k = a->keyboard_read();
    if (quit(k))
      return 0;
    unsigned b = k == 'd' || k == 'D'   ? 10
                 : k == 'h' || k == 'H' ? 16
                 : k == 'b' || k == 'B' ? 2
                                        : 0;
    if (!b)
      continue;
    char text[40];
    uint32_t n;
    if (!input(a, "Value: ", text) || !parse(text, b, UINT32_MAX, &n)) {
      out(a, "Invalid or overflow.\n");
      waitkey(a);
      continue;
    }
    out(a, "DEC ");
    number(a, n, 10);
    out(a, "\nHEX ");
    number(a, n, 16);
    out(a, "\nBIN ");
    number(a, n, 2);
    out(a, "\n");
    waitkey(a);
  }
}
#elif APP_KIND == 2
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS))
    return -1;
  for (;;) {
    header(a, "UNIT DESK / everyday conversion");
    out(a, "1 inches to mm\n2 feet to cm\n3 pounds to kg\n4 km to miles\n5 "
           "litres to US gallons\nQ exit\n");
    int k = a->keyboard_read();
    if (quit(k))
      return 0;
    if (k < '1' || k > '5')
      continue;
    char b[40];
    uint32_t v;
    if (!input(a, "Whole units (0-10000): ", b) || !parse(b, 10, 10000, &v)) {
      out(a, "Invalid value.\n");
      waitkey(a);
      continue;
    }
    static const uint32_t scale[] = {25400, 30480, 454, 621, 264};
    static const char *const label[] = {" mm", " cm", " kg (approx)",
                                        " mi (approx)", " US gal (approx)"};
    fixed(a, v * scale[k - '1']);
    out(a, label[k - '1']);
    out(a, "\n");
    waitkey(a);
  }
}
#elif APP_KIND == 3
static bool leap(unsigned y) {
  return divmod(y, 4, 0) * 4 == y &&
         (divmod(y, 100, 0) * 100 != y || divmod(y, 400, 0) * 400 == y);
}
static bool ordinal(const char *s, uint32_t *days) {
  unsigned len = 0;
  while (s[len])
    len++;
  uint32_t v;
  if (len != 8 || !parse(s, 10, 20991231, &v))
    return false;
  uint32_t md, m, d, y = divmod(v, 10000, &md);
  m = divmod(md, 100, &d);
  static const unsigned sizes[] = {31, 28, 31, 30, 31, 30,
                                   31, 31, 30, 31, 30, 31};
  if (y < 1900 || y > 2099 || m < 1 || m > 12 || d < 1 ||
      d > sizes[m - 1] + (m == 2 && leap(y)))
    return false;
  uint32_t n = 0;
  for (unsigned i = 1900; i < y; i++)
    n += 365u + leap(i);
  for (unsigned i = 1; i < m; i++)
    n += sizes[i - 1] + (i == 2 && leap(y));
  *days = n + d - 1;
  return true;
}
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS))
    return -1;
  for (;;) {
    header(a, "DATE DESK / interval calculator");
    out(a, "Years 1900-2099; YYYYMMDD\nD compare dates  Q exit\n");
    int k = a->keyboard_read();
    if (quit(k))
      return 0;
    if (k != 'd' && k != 'D')
      continue;
    char b[40];
    uint32_t start, end;
    if (!input(a, "Start: ", b) || !ordinal(b, &start) ||
        !input(a, "End: ", b) || !ordinal(b, &end)) {
      out(a, "Invalid calendar date.\n");
      waitkey(a);
      continue;
    }
    out(a, "Elapsed days: ");
    if (end < start) {
      out(a, "-");
      number(a, start - end, 10);
    } else
      number(a, end - start, 10);
    out(a, "\n");
    waitkey(a);
  }
}
#elif APP_KIND == 4
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS))
    return -1;
  for (;;) {
    header(a, "RESISTOR DESK / four-band");
    out(a, "Black 0 Brown 1 Red 2 Orange 3\nYellow 4 Green 5 Blue 6 Violet "
           "7\nGrey 8 White 9\nR read bands  Q exit\n");
    int k = a->keyboard_read();
    if (quit(k))
      return 0;
    if (k != 'r' && k != 'R')
      continue;
    char b[40];
    if (!input(a, "Three digits (bands 1-3): ", b) || b[0] < '1' ||
        b[0] > '9' || b[1] < '0' || b[1] > '9' || b[2] < '0' || b[2] > '6' ||
        b[3]) {
      out(a, "Invalid; multiplier 0-6 only.\n");
      waitkey(a);
      continue;
    }
    uint32_t v = (uint32_t)(10 * (b[0] - '0') + b[1] - '0');
    for (int i = 0; i < b[2] - '0'; i++)
      v *= 10;
    out(a, "Resistance: ");
    number(a, v, 10);
    out(a, " ohms\nTolerance band: G gold +/-5%\nS silver +/-10%, B brown "
           "+/-1%\nR red +/-2%, Q cancel\n");
    k = a->keyboard_read();
    const char *t = k == 'g' || k == 'G'   ? "5"
                    : k == 's' || k == 'S' ? "10"
                    : k == 'b' || k == 'B' ? "1"
                    : k == 'r' || k == 'R' ? "2"
                                           : 0;
    if (t) {
      out(a, "Tolerance: +/-");
      out(a, t);
      out(a, "%\n");
    } else
      out(a, "Tolerance not selected.\n");
    waitkey(a);
  }
}
#elif APP_KIND == 5
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_TIMER |
                    MAPP_CAP_YIELD) ||
      !a->timer_millis || !a->timer_sleep || !a->keyboard_try_read || !a->yield)
    return -1;
  for (;;) {
    header(a, "FOCUS DESK / countdown");
    out(a, "S set minutes  Q exit\n");
    int k = a->keyboard_read();
    if (quit(k))
      return 0;
    if (k != 's' && k != 'S')
      continue;
    char b[40];
    uint32_t m;
    if (!input(a, "Minutes (1-99): ", b) || !parse(b, 10, 99, &m) || !m) {
      out(a, "Invalid duration.\n");
      waitkey(a);
      continue;
    }
    uint32_t remain = m * 60000u, last = a->timer_millis(), shown = UINT32_MAX;
    bool paused = false;
    while (remain) {
      uint32_t now = a->timer_millis(), dt = now - last;
      last = now;
      if (!paused)
        remain = dt >= remain ? 0 : remain - dt;
      uint32_t sec = divmod(remain + 999, 1000, 0);
      if (sec != shown) {
        shown = sec;
        header(a, "FOCUS DESK");
        uint32_t r;
        number(a, divmod(sec, 60, &r), 10);
        out(a, ":");
        if (r < 10)
          out(a, "0");
        number(a, r, 10);
        out(a, paused ? " PAUSED\n" : " RUNNING\n");
        out(a, "Space pause/resume  Q exit\n");
      }
      k = a->keyboard_try_read();
      if (quit(k))
        return 0;
      if (k == ' ') {
        paused = !paused;
        shown = UINT32_MAX;
      }
      a->yield();
      a->timer_sleep(50);
    }
    out(a, "Session complete.\n");
    if ((a->capabilities() & MAPP_CAP_AUDIO) && a->audio_tone)
      a->audio_tone(880, 250);
    waitkey(a);
  }
}
#elif APP_KIND == 6
static const char *const maps[3][8] = {
    {"S..#...P", ".#.#.#..", ".#...#..", "...#....", "##.#.##.", "P..#....",
     ".#...#..", "...#..PE"},
    {"S.#....P", "..#.#...", "....#.#.", "###...#.", "P...#...", "..#...#.",
     "..#.#...", "P......E"},
    {"S....#P.", "###..#..", "P....#..", ".###....", ".....##.", "..#.....",
     "..#.###.", "P......E"}};
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS | MAPP_CAP_GFX) ||
      !a->gfx_create || !a->gfx_clear || !a->gfx_rect || !a->gfx_fill_rect ||
      !a->gfx_present || !a->gfx_destroy || !a->gfx_palette ||
      !a->display_set_cursor)
    return -1;
  void *g = a->gfx_create(160, 160);
  if (!g) {
    out(a, "Graphics unavailable.\n");
    return -1;
  }
  a->gfx_palette(0, 0x101820);
  a->gfx_palette(1, 0x274451);
  a->gfx_palette(2, 0xF4B860);
  a->gfx_palette(3, 0x80D6A0);
  a->gfx_palette(4, 0xF0E9D6);
  unsigned level = 0, x = 0, y = 0, moves = 0, collected = 0;
  volatile uint8_t taken[8];
  for (unsigned j = 0; j < 8; j++)
    taken[j] = 0;
  header(a, "COURIER TRAIL");
  out(a, "Collect 3 parcels, reach exit.\nArrows/WASD  R reset  Q exit\n");
  for (;;) {
    a->gfx_clear(g, 0);
    for (unsigned j = 0; j < 8; j++)
      for (unsigned i = 0; i < 8; i++) {
        char c = maps[level][j][i];
        int px = (int)i * 20, py = (int)j * 20;
        a->gfx_rect(g, px, py, 20, 20, 1);
        if (c == '#')
          a->gfx_fill_rect(g, px + 1, py + 1, 18, 18, 1);
        if (c == 'P' && !(taken[j] & (1u << i)))
          a->gfx_fill_rect(g, px + 6, py + 6, 8, 8, 2);
        if (c == 'E')
          a->gfx_rect(g, px + 3, py + 3, 14, 14, 3);
      }
    a->gfx_fill_rect(g, (int)x * 20 + 5, (int)y * 20 + 5, 10, 10, 4);
    a->gfx_present(g, 80, 66);
    a->display_set_cursor(0, 15);
    out(a, "Level ");
    number(a, level + 1, 10);
    out(a, " Parcels ");
    number(a, collected, 10);
    out(a, "/3 Moves ");
    number(a, moves, 10);
    out(a, "    ");
    int k = a->keyboard_read();
    if (quit(k))
      break;
    if (k >= 'A' && k <= 'Z')
      k += 'a' - 'A';
    if (k == 'r') {
      x = y = moves = collected = 0;
      for (unsigned j = 0; j < 8; j++)
        taken[j] = 0;
      continue;
    }
    int nx = (int)x, ny = (int)y;
    if (k == 'w' || k == 0xB5)
      ny--;
    else if (k == 's' || k == 0xB4)
      ny++;
    else if (k == 'a' || k == 0xB6)
      nx--;
    else if (k == 'd' || k == 0xB7)
      nx++;
    else
      continue;
    if (nx < 0 || nx > 7 || ny < 0 || ny > 7 || maps[level][ny][nx] == '#')
      continue;
    x = (unsigned)nx;
    y = (unsigned)ny;
    if (moves < 99999)
      moves++;
    if (maps[level][y][x] == 'P' && !(taken[y] & (1u << x))) {
      taken[y] |= (uint8_t)(1u << x);
      collected++;
    }
    if (maps[level][y][x] == 'E' && collected == 3) {
      level++;
      if (level == 3) {
        a->display_set_cursor(0, 17);
        out(a, "All routes delivered!\n");
        (void)a->keyboard_read();
        break;
      }
      x = y = moves = collected = 0;
      for (unsigned j = 0; j < 8; j++)
        taken[j] = 0;
    }
  }
  a->gfx_destroy(g);
  a->display_clear();
  return 0;
}
#elif APP_KIND == 7
static bool positive(const mapp_api_t *a, const char *prompt, uint32_t max,
                     uint32_t *value) {
  char b[40];
  return input(a, prompt, b) && parse(b, 10, max, value) && *value != 0;
}
static void ratio(const mapp_api_t *a, uint32_t n, uint32_t d) {
  uint32_t rounded = divmod(n * 1000u + d / 2u, d, 0);
  if (!rounded)
    out(a, "<0.001");
  else
    fixed(a, rounded);
}
int32_t mapp_main(const mapp_api_t *a, int32_t argc, char **argv) {
  (void)argc;
  (void)argv;
  if (!ready(a, MAPP_CAP_DISPLAY | MAPP_CAP_KEYS))
    return -1;
  for (;;) {
    header(a, "WORKSHOP DESK");
    out(a, "G gear ratio\nR nominal spindle RPM (metric)\nQ exit\n");
    int k = a->keyboard_read();
    if (quit(k))
      return 0;
    uint32_t x, y;
    if (k == 'g' || k == 'G') {
      if (!positive(a, "Driver teeth (1-10000): ", 10000, &x) ||
          !positive(a, "Driven teeth (1-10000): ", 10000, &y)) {
        out(a, "Invalid value.\n");
      } else {
        out(a, "Reduction ratio: ");
        ratio(a, y, x);
        out(a, ":1\nOutput turns per input turn: ");
        ratio(a, x, y);
        out(a, "\n");
      }
    } else if (k == 'r' || k == 'R') {
      if (!positive(a, "Surface speed m/min (1-1000): ", 1000, &x) ||
          !positive(a, "Diameter mm (1-1000): ", 1000, &y)) {
        out(a, "Invalid value.\n");
      } else {
        /* RPM = 1000 * surface speed / (pi * diameter).
           318.310 approximates 1000/pi; round to whole RPM.
           Bounds keep the numerator and denominator in uint32_t. */
        uint32_t d = y * 1000u;
        out(a, "Nominal RPM: ");
        number(a, divmod(318310u * x + d / 2u, d, 0), 10);
        out(a, "\nMath only; not a machine setting.\n");
      }
    } else
      continue;
    waitkey(a);
  }
}
#endif
