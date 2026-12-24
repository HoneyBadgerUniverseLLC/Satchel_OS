# Satchel/OS host simulator

Run a `tools/sdk` app on the desktop against the *same* ABI, the same
`core/gfx.c` surface engine, and the same `core/mixer.c` the firmware
links. No SDL, no window, no hardware:

```sh
make -C tools/sim APP=plasma          # build, run 4 s, screenshot
make -C tools/sim APP=hello           # text app: output on stdout
make APP=plasma run=0                 # just build
make -B APP=plasma CFLAGS='-O2 -g -Wall -Wextra -Wshadow -Wundef -Werror -DMAPP_AUTOQUIT_MS=800'  # rebuild with a shorter timeout
```

The app source is unchanged: `runtime.c` implements `mapp_api_t` v3
headlessly. Graphics surfaces render through the real indexed gfx core;
when `mapp_main` returns, the last presented frame is written as
`shots/NAME.png`. Files are sandboxed under `build/simroot/`, and the
network reports offline (no `MAPP_CAP_NETWORK`).

The simulator is what CI uses to screenshot every example app for the
gallery, and it doubles as the fastest edit-and-see loop:

```sh
make -C tools/sim APP=mygame run=0   # build
./tools/sim/build/mygame             # run + screenshot
```

Limitations: `gfx_char` uses a compact 5x7 font rather than the panel's
8x16 bitmap, audio is mixed but discarded, and without a script, keyboard input returns a virtual `q` after
the compile-time `MAPP_AUTOQUIT_MS`. Timing is real, not simulated.


## Scripted keyboard input

Set `MAPP_KEY_SCRIPT` when running a simulator app, rather than editing
the application:

```sh
cd tools/sim
make APP=plasma run=0
MAPP_KEY_SCRIPT='250:65,250:66,1000:113' ./build/plasma
make test-keys
```

Each comma-separated event is `elapsed-ms:keycode` (decimal values).
Here A and B become available after 250 ms, then q after 1000 ms. Up to
64 events are accepted; the time must be nondecreasing and range from 0
to 60000 ms, and keycodes from 0 to 2147483647. No whitespace, signs or
trailing separators; malformed input fails before the app starts.
Blocking and nonblocking reads consume the same events in listed order.
After the queue empties, the legacy repeated q fallback begins no earlier
than the compiled autoquit time or 50 ms after the last scheduled event.
Absent the variable, original behavior is unchanged. Line input, device
firmware and ABI are untouched. Timing uses the host monotonic clock;
this is not a full PicoCalc hardware emulator.

The host regression target uses a synthetic app and a fresh scratch
directory, checking ordering, mixed read modes, bounds, malformed input
and default behavior. It also runs within `make sim-check`.

## Optional SDL graphical viewer

SDL2 is optional and off by default; the headless build above never links
SDL. Build a separate viewer binary when SDL2 is installed:

```sh
make -C tools/sim APP=plasma SDL=1 run=0   # -> build/plasma-sdl
./tools/sim/build/plasma-sdl
```

The viewer creates a resizable 320x320 window on the application thread and
owns its SDL state privately. Each presented surface is placed at its
`gfx_present` origin inside a persistent black 320x320 logical panel, honoring
the surface's gfx dirty rectangle and presenting a clean surface in full like
the firmware panel bridge. The square panel is then scaled uniformly and
centered with letterbox bars in the window. Resize/expose events repaint the
current frame. The window stays hidden until all SDL resources initialize; a
missing display fails before the app starts and writes no screenshot.
Screenshots via `MAPP_SHOTS_DIR` still work.

Key presses mirror the firmware key codes from `picocalc/src/core/kbd_core.c`,
`kbd.c`, `syscall.h` and `main.c`:

| Input | Satchel key code |
| --- | --- |
| Printable ASCII, honoring Shift/Caps (US shifted symbols) | ASCII `0x20..0x7E` |
| Ctrl+A..Z, Ctrl+] | `1..26`, `0x1D` |
| Esc, Shift+Esc (Break, non-terminal `kbd_getc`) | `27`, `3` |
| Up, Down, Left, Right | `0xB5`, `0xB4`, `0xB6`, `0xB7` |
| Backspace, Tab, Enter | `8`, `9`, `13` |
| Key releases, key repeats, modifiers-only, unhandled keys | ignored |

Mapped key presses are queued in arrival order up to 64 entries; a full queue
drops newer keys. Each poll drains at most 64 SDL events. A window-close or
quit request hides the window, clears queued input and stops presentation;
the app's `keyboard_try_read`/`keyboard_read` then return `'q'` so a
cooperative native app can return. Native apps cannot be forcibly preempted.
When `MAPP_KEY_SCRIPT` is set, scripted input stays authoritative and the
legacy autoquit applies; without a script the interactive viewer does not
inject the automatic `q`. Window and keyboard calls must stay on the thread
that opened the viewer.

The optional contract tests use the SDL dummy driver and synthetic events
(rendering accuracy and clipping, dirty-rectangle composition, ordering, key
mapping, queue bounds, close/quit, resize, missing display, repeated
init/shutdown, owning-thread rejection and scripted-mode integration):

```sh
make -C tools/sim test-sdl
make sim-sdl-check
SIM_TEST_CFLAGS='-fsanitize=address,undefined -fno-omit-frame-pointer' sh tools/sim/test_sdl.sh
sh tools/sim/test_sdl.sh gui   # separate real-desktop smoke; needs a GUI session
```
