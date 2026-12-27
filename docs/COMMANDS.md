# RASH Command Reference — Satchel/OS 7

This is the canonical reference for all built-in commands and apps.
For the user-friendly tour, see [USER_GUIDE.md](USER_GUIDE.md) and [7.0 workflows](WORKFLOWS.md). The [generated registry](COMMANDS.generated.md) lists every registered name, including aliases; availability depends on board and build flags.

## Conventions

- `arg` — required argument
- `[arg]` — optional argument
- Multiple commands can be chained on one line with `;`, `&&`, or `||`
- Output can be redirected with `> file` (truncate) or `>> file` (append)
- Aliases are expanded before dispatch (`alias ll="ls -l"`)
- `ls` and `browse` show VFAT long names when present; paths may use them
- `$NAME`, `${NAME}`, `$?`, and `$((EXPR))` are expanded before dispatch
- Unquoted wildcards (`*`, `?`, `[abc]`) run the command once per match
- Pipelines (`cmd1 | cmd2 | cmd3`) are buffered in RAM; `-` or no file reads the upstream stage.
  Up to 4 stages are supported and each intermediate result is capped at 4 KiB;
  longer output prints `pipe: output truncated`
- Unquoted wildcards match 8.3 and VFAT long names; matched names with spaces are quoted automatically
- `/PROFILE.CFG` runs at boot; use it for aliases, variables, and `PROMPT`
- `Ctrl-C` cancels long-running commands
- `Ctrl-R` searches command history

## System

| Command                    | Description                                            |
|----------------------------|--------------------------------------------------------|
| `services` | Inspect SD, copy, reminder and network availability. Use services on or off to enable or disable job polling at editor input prompts. |
| `bg ntp IPv4` | Start one five-second sync on connected Pico 2 W. `fg ntp` waits and `kill ntp` cancels. |
| `hbdir HOST:PORT/h/ROOM PEER` | Show an incoming HB Link offer and its verification details. |
| `hbcat HOST:PORT/h/ROOM` | List an HB Link v1 or v2 catalog (Pico 2 W). |
| `commander2 HOST:PORT/h/ROOM DIR` | Compare by name, size and SHA-256; preview and confirm verified missing-file pull/push/sync with v2 (Pico 2 W). |
| `startx` | Open Burrows Micro. Tab reopens recent apps, A opens the task manager. Esc returns to RASH. |
| `bg cp SOURCE NEWFILE` | Queue one new SD file up to 16 KiB. Any write or remount invalidates the pending copy. |
| `fg copy` | Follow the copy. Esc pauses, Ctrl-C cancels. |
| `bg copy` | Resume a paused copy. Use `kill copy` to cancel. |
| `remind SECONDS TEXT` | Schedule a shell reminder (1–86400 seconds, 47 bytes maximum) |
| `jobs` | List legacy jobs and scheduled task states |
| `ps` | Alias for jobs |
| `kill ID` | Cancel a pending reminder by number |
| `schedule` | List, add once/repeating reminders or bounded read-only hashes, pause, resume, cancel or clear finished tasks. |
| `taskmgr` | Open the Task Scheduler activity screen. |
| `version`                  | Print firmware version, build timestamp, project URL   |
| `uname [-a]`               | OS name; with `-a` adds hardware/build details         |
| `sysinfo`                  | Live core, heap minimum/fragmentation, stack high-water, open handles, SD throughput, and battery-gauge diagnostics |
| `gfxbench [-n N] [-big] [-quiet]` | Measure full-surface and dirty-rect panel throughput |
| `plot EXPR` / `graph EXPR` | Graph an integer expression of `x` over -80..79 |
| `graphlab EXPR` | Scientific 2D graph with decimal arithmetic, scientific functions, pan and zoom |
| `setup` | Re-run the first-boot wizard (name, palette, backlight, Wi-Fi) |
| `ramdisk [op ...]`         | In-memory files: `ls`, `cat NAME`, `write NAME TEXT`, `rm NAME` |
| `dmesg`                    | Kernel-style boot log                                  |
| `reboot`                   | Soft reset via watchdog                                |
| `shutdown` / `halt` / `poweroff` | Flush state, blank display, halt CPU             |
| `sleep`                    | Display-off low-power mode (any key wakes)             |
| `sleep MS`                 | Pause for MS milliseconds (script use)                 |
| `clear`                    | Clear screen                                           |
| `battery`                  | Show battery percentage and charging state             |
| `kbdtest`                  | Bounded keyboard controller self-test: key/battery registers, errors, recoveries |
| `backlight N`              | Set display/keyboard backlight level                   |
| `echo TEXT`                | Print text                                             |
| `id`                       | Always prints `picoos`                              |
| `true` / `false`           | Exit status helpers (for scripts)                      |
| `lock`                     | Screen lock with a 4-digit PIN (not encryption)         |
| `screenshot [file]`        | Save current LCD text cells to a file                  |
| `hbcapture`                | Stream one explicit versioned LCD text snapshot over serial for HB Link |
| `cursor [STYLE]`           | Configure shell cursor (`on off block underscore`)   |

## File System

| Command                      | Description                                          |
|------------------------------|------------------------------------------------------|
| `mount` / `umount` / `unmount` | Mount/unmount the SD card                          |
| `ls [-l] [path]`             | List directory                                       |
| `dir [path]`                 | Alias for `ls`                                       |
| `cd [path]`                  | Change working directory (persistent)                |
| `pwd`                        | Print working directory                              |
| `touch <file>`               | Create empty file                                    |
| `mkdir <path>`               | Create directory                                     |
| `rm [-rRf] <path>`           | Remove file (or recursively for directories)         |
| `trash <path>`               | Move an SD file safely into `/TRASH` with byte verification |
| `restore <name> <dest>`      | Restore `/TRASH/<name>` to a new destination         |
| `snapshot save <file>`       | Save a byte-verified copy under `/SNAPSHOTS` mirroring the file path |
| `snapshot list <file>`       | List snapshots for an SD file                        |
| `snapshot restore <file> <id> <dest>` | Restore a snapshot to a new destination without overwriting |
| `snapshot delete <file> <id>` | Delete one snapshot without modifying the source file |
| `cp [-r] <src> <dst>`        | Copy a file or directory recursively; refuses existing destinations; `ram:NAME` for RAM |
| `mv <src> <dst>`             | Move a file; works across SD and `ram:NAME` disks     |
| `rename <old> <new>`         | Rename within the same directory                     |
| `cat <file>`                 | Display file contents                                |
| `sdinfo`                     | Show SD-card status and geometry                     |
| `sdread LBA`                 | Read and inspect a raw SD block                      |
| `sdcheck`                    | Check card and FAT geometry. Use `sdcheck full` for file reads |
| `backup create [DIR]`        | Copy known shell and app data into a versioned directory |
| `backup list [DIR]`          | List a backup directory                              |
| `backup restore [DIR]`       | Restore only missing files; existing files are skipped |
| `more <file>` / `less`       | Paged display                                        |
| `pager <file>`               | Paged display alias                                  |
| `head [-n N] <file>`         | First N (or 10) lines                                |
| `tail [-n N] <file>`         | Last N (or 10) lines                                 |
| `wc [-lwc] <file>`           | Line / word / byte counts                            |
| `cut -dCHR -fN <file>`       | Extract a column                                     |
| `sort <file>`                | Sort lines                                           |
| `rev <file>`                 | Reverse characters per line                          |
| `uniq <file>`                | Collapse adjacent duplicate lines                    |
| `grep [-i] PATTERN <file>`   | Regex search                                         |
| `tr [-d] SET1 [SET2] [file]` | Translate or delete characters (`a-z`, `\n`)       |
| `sed s/OLD/NEW/[g] [file]`  | Literal substitution                                 |
| `md <file>` / `markdown`    | Render Markdown for the LCD                          |
| `find <path> -name PATTERN`  | Find files                                           |
| `tree [path]`                | Recursive tree view                                  |
| `du <path>`                  | Disk usage                                           |
| `df` | Quick SD capacity check plus RAM usage. Use `df full` for a cancellable allocation scan |
| `disk` / `space`             | Aliases for `df`                                     |
| `stat <file>`                | File metadata                                        |
| `hexdump` / `xxd` / `od`     | Binary dump                                          |
| `hexedit` / `hex`            | Hex editor (files larger than the buffer open view-only) |
| `strings <file>`             | Printable ASCII runs                                 |
| `diff <a> <b>`               | Line-based diff                                      |
| `base64 [-d] [-o OUT] <file>`| Encode (default) or decode (`-d`) a file; never overwrites input |
| `crc32 <file>`               | CRC-32 (ISO-HDLC) checksum of a file                 |
| `tee <file>`                 | Tee stdin to file (and stdout)                       |
| `write <file>`               | Read stdin until `.` line, write to file             |
| `edit <file>` / `bedit`      | Line editor (`run` executes the buffer as Tiny C; long lines refused) |
| `commander` | Burrows Commander dual-pane browser with verified multi-file/recursive transfers, ZIP browser, search and filters |
| `zipdesk` | ZIP directory listing, multi-file and streaming recursive ZIP creation and extraction |
| `fileqa /QA6XXXX` | Hardware qualification command (only in SATCHEL_FILEQA builds); creates a new scratch directory, never overwrites an existing directory |
| `browse` / `files`           | Visual file browser                                  |
| `hbwork [DIR]` | HB Workbench: project source browser, create/edit, Ctrl+R run and Ctrl+Q step |

## Shell

| Command                 | Description                                              |
|-------------------------|----------------------------------------------------------|
| `history`               | Show command history                                     |
| `man [topic]`           | Show detailed help pages                                 |
| `help -k KEYWORD`       | Search command names and groups                          |
| `alias [name=value]`    | List or define aliases                                   |
| `unalias <name>`        | Remove alias                                             |
| `env`                   | Show environment / variables                             |
| `set X=Y`               | Set a shell variable                                     |
| `unset NAME`            | Remove a shell variable                                  |
| `read [-p TEXT] NAME...`| Read a line into one or more variables                   |
| `which CMD...` / `type` | Locate a command, alias, or file                         |
| `expr EXPR`             | Evaluate an integer expression                           |
| `script <file>`         | Run a script through the full shell parser (also `. FILE`) |
| `watch CMD [SEC]`       | Re-run a shell command every SEC (default 2) until any key |
| `yes [STRING]`          | Repeatedly print STRING                                  |
| `seq N` / `seq A B`     | Numeric sequence                                         |
| `hello`                 | Greeting (sample command)                                |
| `basename PATH`         | Print final path component                               |
| `dirname PATH`          | Print parent directory component                         |
| `help`                  | Show categorized help                                    |
| `time CMD`              | Run CMD and print wall-clock elapsed time                |
| `repeat N CMD`          | Run CMD N times (1–1000)                                 |
| `printf FORMAT [ARGS...]` | Formatted print with `\n` / `%s` / `%d` / `%x`         |

## Time & Calendar

| Command           | Description                                              |
|-------------------|----------------------------------------------------------|
| `date`            | Show current date/time                                   |
| `date YYYY-MM-DD HH:MM:SS` | Set the software RTC manually                   |
| `uptime`          | Show time since boot                                     |
| `clock`           | Full-screen clock app                                    |
| `cal` / `calendar`| Month / planner views                                    |

## Calculator / Programming

| Command                | Description                                          |
|------------------------|------------------------------------------------------|
| `calc EXPR` / `calc`   | Quick math (RPN + infix)                             |
| `basic [file]`         | BASIC interpreter                                    |
| `tcc` / `tinyc`        | Tiny C interpreter                                   |
| `pilot [FILE]`   | HB PILOT interpreter, source file or built-in demo |
| `forth`                | Forth interpreter                                    |

## Networking (Pico 2W only)

| Command                          | Description                                  |
|----------------------------------|----------------------------------------------|
| `wifi scan` / `wifi connect` | Manage WiFi                            |
| `wifi startup on` / `wifi startup off` | Opt in/out of Wi-Fi at boot |
| `wifi status` / `wifi forget`    | Connection state / saved-network management  |
| `wifi diag [on\|off]`            | Verbose connection trace (off by default)    |
| `ifconfig`                       | Show IP / netmask / gateway / DNS            |
| `ping HOST`                      | ICMP ping                                    |
| `dns HOST`                       | Resolve hostname                             |
| `ntp [server]`                   | Sync RTC from NTP                            |
| `fetch URL`                      | HTTP or verified HTTPS GET (display body)     |
| `wget URL FILE`                  | HTTP or verified HTTPS GET to file            |
| `radio URL`                     | Live HTTP MP3 Internet radio on Pico 2 W; +/- volume, Esc stop |
| `weather [LOCATION]`             | Fetch weather forecast                       |
| `irc HOST PORT NICK CHAN`        | Minimal IRC client                           |
| `telnet HOST PORT`               | Telnet client                                |
| `hblink` | `hblink HOST:PORT/h/ROOM PATH`: access shared LAN applications; private IPv4 and 16 lowercase hex room characters only. Trusted LAN, non-sensitive text. |
| `hbget` | `hbget HOST:PORT/h/ROOM FROM ID SIZE SHA256 NEWNAME`: retrieve 1–4096 bytes from mac or gizmo; require a new root 8.3 filename, matching size and SHA-256, then verify readback. |
| `hbput` | `hbput HOST:PORT/h/ROOM TO ROOTFILE`: send an existing root 8.3 file of 1–4096 bytes to mac or gizmo; verify the relay digest. Inspect failed offers before retrying. |
| `hblife` | `hblife HEXROWS`: compute a packed Life stripe locally from 3–10 hex-encoded bytes including two halo rows. |
| `hblifework` | `hblifework HOST:PORT/h/ROOM`: request one bounded Life work unit over Wi-Fi and submit its computed result. |
| `mpkg` / `packages` / `pkg`      | Package manager (see below)                  |
| `depot [SEARCH]` | Satchel Depot: browse BITE apps on the selected catalogue; Enter for details and explicit install/update/remove. |
| `netstat`                        | Show open sockets                            |

### Satchel Depot (Pico 2 W)

`depot [SEARCH]` opens the selected BITE catalogue without initiating a
network connection. Enter opens details; I installs a new BITE, U updates
an installed version, R removes after confirmation, Esc returns. Local
artifacts can be installed offline. Existing BITE trust/compatibility and
digest checks apply; modified or unmanaged files are not overwritten.
`depot refresh` explicitly retrieves the configured HTTPS repository;
`depot installed` and `depot verify` show installed package state and hashes.
See [Satchel Depot](SATCHEL-DEPOT.md) for the submission policy.

### mpkg — package manager

`mpkg` fetches a JSON repository index over certificate-verified HTTPS or
reads a local catalogue from the SD card, checks every artifact against its
SHA-256 digest, and installs it on the SD card. It is compiled only into the
Pico 2 W image; other builds answer with a one-line explanation and link no
download or crypto code.

| Command | Description |
| --- | --- |
| `mpkg repo [URL]` | Show or save the index URL in `/MPKG.CFG` |
| `mpkg update` | Download and cache the online index at `/apps/repo.json` |
| `mpkg catalog [PATH]` | Show the active catalogue or select a local SD index |
| `mpkg list [TEXT]` | Search name, version, kind, description, publisher and source; `*` installed, `+` upgrade available |
| `mpkg info NAME` | Version, size, kind, digest, provenance, local compatibility, and install status |
| `mpkg install NAME [--local\|--trust\|--force]` | Verify and install; native BITE needs confirmation or `--trust` |
| `mpkg upgrade [NAME\|--all] [--local\|--trust]` | Upgrade one package or everything installed |
| `mpkg installed` | Packages recorded on this card |
| `mpkg remove NAME` | Delete the file and its state entry |
| `mpkg verify` | Re-hash installed files and re-check BITE compatibility |

Destinations are fixed by package kind: `mapp` → `/apps`, `theme` →
`/themes`, `script` → `/bin`. Installation state lives in
`/apps/.mpkg-state.json`; `/MPKG.CFG` stores `REPO=` and `CATALOG=`.
Artifacts install through a staging file and backup swap, so a failed or
interrupted install restores the previous copy on the next install/remove.
Native BITE packages are checked against the running firmware's ABI,
firmware range, architecture, capabilities, and 16 KiB arena before replacing
an installed file, and require confirmation unless `--trust` is supplied.
Installing never executes the package.

Offline SD catalogue:

```text
mpkg catalog /HUB/index.json     # validate and select a local index
mpkg list
mpkg install hello --local --trust
```

`--local` resolves the artifact beside the selected catalogue (for example
`/HUB/hello.bite`) and never uses the network. Without `--local`, a matching
local artifact is preferred and HTTPS is used only when it is absent or does
not match the index. A TLS connection needs a PEM CA certificate at
`/CA.CRT` and a set clock (`ntp` or `date`).

#### Repository index format

```json
{
  "schema": 1,
  "name": "Example repository",
  "packages": [
    {
      "name": "hello",
      "version": "1.0.0",
      "kind": "mapp",
      "file": "hello.bite",
      "url": "https://example.org/pkgs/hello-1.0.0.bite",
      "sha256": "e3b0c44298fc1c149afbf4c8996fb92427ae41e4649b934ca495991b7852b855",
      "size": 4096,
      "description": "Hello world module",
      "publisher": "alice",
      "source": "https://github.com/alice/hello"
    }
  ]
}
```

- `schema` must be `1`.
- `kind` is `mapp`, `theme`, or `script`.
- `file` is a bare name; path separators and `..` are rejected.
- `sha256` is the lowercase or uppercase hex digest of the artifact.
- `size` is required and bounded: it aborts oversized downloads early.
- `publisher` and `source` are optional, self-declared provenance metadata
  (`source` must be HTTPS). A digest proves the file matches the index; it
  does not authenticate the publisher or replace trusting the source.
- Entries that fail validation are skipped and counted; the rest still load.

The active catalogue is read on every command. `mpkg update` caches the
online index at `/apps/repo.json`; `mpkg catalog PATH` selects an SD index
without copying it, so artifacts stored beside that index can be installed
offline.

#### Community hub

`tools/hub/` builds such an index from GitHub without any server: app
repositories tagged with the `picoos-app` topic are discovered, their
release assets indexed, and the result published to Pages. Point a device at
it with `mpkg repo https://<owner>.github.io/<repo>/index.json`.

`sha256` is mandatory on every entry; the loader silently drops packages
without one, so the indexer always records a digest (from a published
`.sha256` sidecar, or by hashing the artifact itself). Indexer output also
records the repository owner and URL as self-declared provenance, and the
gallery labels digests as integrity checks rather than publisher
signatures. `tools/hub/offline_catalog.py` packages an index and verified
artifacts into an SD directory (`index.json` plus package files). See
[`tools/hub/README.md`](../tools/hub/README.md) and the ready-to-use
[`tools/hub/template/`](../tools/hub/template) app repository.

## Personal Productivity

| Command                | Description                                          |
|------------------------|------------------------------------------------------|
| `notes` / `memo`       | Note pad (persistent)                                |
| `journal` / `diary`    | Dated journal                                        |
| `records` | Offline expense (USD), mileage (miles), fuel (gallons/USD) and new-file CSV export |
| `todo` / `tasks`       | Todo list                                            |
| `planner` / `agenda` / `plan` | Daily / weekly planner                        |
| `planner import FILE`       | Merge validated `YYYY-MM-DD|TEXT` entries      |
| `planner export [FILE]`     | Export planner entries in the import format    |
| `planner remind`            | Show today's entries when the clock is set      |
| `habits` / `habit`     | Habit tracker with streaks                           |
| `bookmarks` / `favs`   | Path bookmarks (saves CWD)                           |
| `bookmark` / `favorites` | Bookmark aliases                                     |
| `organizer` / `org`    | Daily dashboard and launcher for the six organizer apps |
| `tasks-export`         | Export tasks to CSV file                             |
| `journal-export`       | Export journal entries to Markdown file              |
| `habits-export`        | Export habits to CSV file                            |

## Apps & Games

| Command                    | Description                                       |
|----------------------------|---------------------------------------------------|
| `paint`                    | Pixel-art editor                                  |
| `sprite`                   | Indexed-colour 16x16 sprite editor                |
| `snake`                    | Classic snake (persistent high score)             |
| `tetris`                   | Tetris                                            |
| `galaga`                   | HB Galaga arcade shooter                          |
| `tessera` / `tesseragrid`   | Graphical 64×64 TesseraGrid; Space run/pause, N step, R random, I replay seed, C clear, M presets, U custom rule, B boundary, arrows/WASD move, E edit, +/- speed, P pattern library, T repeat analysis, F save, L load, Q exit |
| `mandelbrot` / `fractal`   | Mandelbrot zoom                                   |
| `piano`                    | On-screen piano (PWM audio)                       |
| `dice` / `coin` / `guess`  | Quick games                                       |
| `2048`                     | 2048 sliding-tile game                            |
| `minesweeper` / `mines`    | Minesweeper                                       |
| `games` / `game`          | Game launcher                                        |
| `stopwatch` / `timer`     | Elapsed time: Space start/stop, L lap, R reset       |
| `pomodoro`                | Focus timer with work and break countdown phases     |
| `units VALUE FROM TO`      | Convert length, weight, or temperature units      |
| `pass [N]` / `password [N]`| Generate a random password of N characters        |
| `home` / `launcher` / `dashboard` | Launcher; dashboard is a keyed status menu          |
| `sysmon` / `monitor` / `status` | Detailed system status                            |
| `term` / `terminal` / `tty` / `serial` | Full-screen VT100/ANSI serial terminal |
| `rawterm`                  | Minimal byte pass-through (no emulation)          |
| `theme`                    | Choose color theme (`noir`, `paper`, `green`, ...) |
| `hw` / `workbench`         | Hardware Workbench overview and pin map           |

## File Transfer

Both protocols stream straight to and from the SD card, so file size is
limited by the card rather than RAM. Transfers run over USB-CDC (`-p usb`) or
a hardware UART (`-p uart1` on GP4/GP5 by default, `-p uart0` for the console
pins).

| Command         | Description                                              |
|-----------------|----------------------------------------------------------|
| `xmodem send FILE [-p usb\|uart0\|uart1] [-b BAUD]` | Send over XMODEM |
| `xmodem recv FILE [-p ...] [-b BAUD]` | Receive to FILE                       |
| `ymodem send FILE [-p ...]` | Send with a name/size header                   |
| `ymodem recv [FILE] [-p ...]` | Receive; FILE is optional with YMODEM         |

CRC-16 mode is requested first and falls back to the 8-bit checksum when the
far end sends a NAK. With YMODEM the announced file name and size are used, so
the received file is not padded out to a block boundary.

## Hardware Workbench

| Command | Description |
| --- | --- |
| `hw` / `workbench` | Command overview |
| `hw pins` | GPIO ownership, free pins, and peripheral placement |
| `logger GP COUNT MS /NEW.CSV` | Capture 1–64 digital samples from a free, already configured input; save a new CSV only when complete |
| `gpio PIN high\|low` | Drive a GPIO (claims it as an output) |
| `gpio read PIN` | Sample a pin |
| `gpio mode PIN in\|out` | Claim and configure a pin |
| `gpio pull PIN up\|down\|none` | Set the internal pull |
| `gpio free PIN` | Release a pin and stop any PWM on it |
| `gpio list` | List free pins |
| `pwm PIN FREQ_HZ DUTY` | Start a PWM output (duty 0-100) |
| `pwm PIN DUTY` | Change the duty of a running output |
| `pwm PIN off` | Stop the output |
| `i2cdetect` / `i2c` | Scan a bus (`[--bus N] [first[-last]]`) |

Pins that belong to the display, microSD, keyboard, audio, radio, or the
serial console are refused; add `--force` to override deliberately. The
`i2cdetect` grid follows the classic `i2cdetect -y` layout with `--` for
"no device" and the address for "present". I2C0 uses GP8/GP9, I2C1 uses
GP2/GP3, and the keyboard bus is restored to 10 kHz after a scan.

### Script bindings

BASIC adds the hardware statements plus a graphics mode and polyphonic sound:

```basic
GPIO 5, 1              : REM drive GP5 high
GPIO READ 5            : REM prints "GPIO 5 = 1"
PWM 5, 1000, 50        : REM 1 kHz at 50% (duty -1 stops)
I2CDETECT              : REM print the bus map
```

```basic
GR 160                 : REM enter 160x160 graphics (80/160/320; TEXT exits)
PSET X, Y [, C]        : REM one pixel            (C defaults to the pen)
LINE X1, Y1, X2, Y2 [, C]
RECT / FRECT X, Y, W, H [, C]   : REM outline / filled rectangle
CIRCLE / FCIRCLE X, Y, R [, C]  : REM outline / filled disc
COLOR INDEX, R, G, B   : REM palette entry (xterm default at GR)
PEN C                  : REM default colour for the statements above
CLS [C]                : REM clear the surface (text screen without GR)
SHOW                   : REM force a present now (normally one per line)
SOUND FREQ_HZ, MS [, VOICE]     : REM square voice 0-3
NOISE MS [, VOICE]              : REM percussion voice
NOSOUND                : REM stop all voices
```

`GR` allocates the indexed surface, presents centred on the panel, and the
interpreter presents the dirty region once per program line. `TEXT`, the end
of a program, `RUN`, or `BYE` all return to text mode and stop any voices.
Legacy starter demos are no longer shipped; write your own BASIC programs.

Forth adds the hardware words plus graphics and sound:

```forth
1 5 gpio!       \ ( value pin -- )
5 gpio@ .       \ ( pin -- value )
50 1000 5 pwm!  \ ( duty freq pin -- )
250 ms          \ ( delay in milliseconds --, presents first )
i2cdetect
```

```forth
80 gr                    \ ( size -- ) enter graphics (80/160/320)
text                     \ back to the text screen
7 pen!                   \ ( color -- ) default drawing colour
40 40 200 pset           \ ( x y c -- ) pixel
4 40 76 40 200 line      \ ( x1 y1 x2 y2 c -- )
4 40 40 10 5 rect        \ ( x y w h c -- ) outline
4 40 40 10 5 frect       \ ( x y w h c -- ) filled
18 40 40 200 circle      \ ( x y r c -- ) outline
4 40 40 11 fcircle       \ ( x y r c -- ) filled
200 255 240 180 color    \ ( index r g b -- ) palette entry
show                     \ present now (also happens per source word)
200 440 sound            \ ( freq ms -- ) square voice
200 noise                \ ( ms -- ) percussion voice
nosound                  \ stop all voices
```

The last argument pushed is on top of the stack, matching `gpio!` and
`pwm!`. This Forth has no loops or conditionals, so animations are written
as a sequence of words (each one presents) interleaved with `ms` delays.
Legacy starter demos are no longer shipped; write your own Forth programs.

## Settings

| Command            | Description                                              |
|--------------------|----------------------------------------------------------|
| `palette` | Search commands and insert a selection at the prompt |
| `clip` | Show length, set, show or clear shared text |
| `resume` | Restore the last editor checkpoint or manage recovery |
| `power` | Session-only display power profile (status, save, normal, off), battery/controller and fixed CPU clock; idle dim in RASH, Burrows and Task Manager (shell-only screensaver) |
| `prefs` | Edit system preferences, then save or cancel |
| `open FILE` | Open a document by type without executing it |
| `recent` | Choose a recent document, list paths, reopen by number or clear the list |
| `settings` / `set` | Global settings app (theme, brightness, etc.)            |

### Workstation tools

| Command | Purpose |
|---|---|
| `control` | Control Center, battery and Wi-Fi status, preferences |
| `sdman` | SD manager, storage use, read-only FAT allocation/mirror check; use `sdman usage` or `sdman check` |
| `quick` | Persistent pins and recent built-ins; use `quick list`, `quick pin APP`, or `quick unpin APP` |
| `guide [QUERY]` | Searchable offline help |
| `diagnostics` | Live system metrics and privacy-safe report; use `diagnostics show` or `diagnostics export` |
| `music [ABSOLUTE-SD-FOLDER]`, `mp3` | Graphical MP3 library/player (Pico 2 / Pico 2 W) |

### Satchel Web, Navigator and Remote Console (Pico 2 W)

Use `web` as `web text https://HOST/PATH` or `web feed https://HOST/PATH` after connecting
Wi-Fi, setting the RTC and installing the relevant PEM trust anchor at
/CA.CRT. Only explicit HTTPS requests, port 443, with a simple host and path;
no credentials, query, redirects, scripts, cookies or automatic refresh.
The RAM-only response limit is 8191 bytes; feed mode shows up to 16 simple
RSS item or Atom entry titles, limited to 120 display characters each. This
is a text reader, not a general browser or full XML parser.

| Command | Purpose |
| --- | --- |
| `web text HTTPS_URL` / `web feed HTTPS_URL` | Bounded verified HTTPS text or feed-title reader |
| `rconsole` | Locally approved, LAN-only authenticated TLS diagnostic session; syntax: rconsole https://HOST[:PORT]; requires /RCON.CRT and masked token; no remote shell |
| `navigator HTTPS_URL` | Satchel Navigator: verified HTTPS text, same limits as Satchel Web |
| `navigator gopher://HOST[:PORT]/[0\|1]SELECTOR` | Explicit unencrypted Gopher text (0) or menu (1); bounded 8191-byte response, 15 s receive deadline, selectable text/menu links. |

Gopher accepts printable selectors (including percent-encoded spaces);
control characters, credentials, unsupported/binary item types, queries
and URL fragments are refused. Text/menu entries (types 0/1) become
selectable links; other menu types are display-only and never requested.

| Command | Purpose |
| --- | --- |
| `navigator gemini://HOST[:PORT]/PATH` | Certificate-verified Gemini text and Gemtext, port 1965 by default, selectable links and manual encoded queries |

Gemini uses TLS with hostname and certificate validity verification, and
requires a set clock. It reads `/GEMINI.CRT` first if present, otherwise
`/CA.CRT`; use a trusted PEM CA or explicitly trusted capsule certificate
that verifies the destination hostname. Obtain it through a trusted
channel; self-signed certificates are not silently accepted. An invalid
Gemini-specific trust file fails closed, not back to HTTPS trust. No
automatic TOFU, redirects, client identities, sensitive input or uploads.
Text is shown as ASCII-safe text. Gemtext link lines are numbered except
inside fenced preformatted blocks. Only text/gemini and text/plain are
displayed; binary content is refused.
The local URI limit is 383 bytes, response limit 8191 bytes including
the status line, META limit 1024 bytes, and TLS exchange deadline 20 s
after DNS/connect. A TLS close notification is required to accept a
complete response. Queries may be entered manually as URI-encoded text;
unescaped controls, credentials and fragments are rejected.


**Navigator link selection (7.0):** open a page, then use
`navigator links` for the LCD menu (Up/Down, Enter, then Y after
reviewing the full destination; Esc cancels). Use `navigator list` to
print the label and full URL, or `navigator N` to follow numbered link N
explicitly from the shell. The first 12 valid links are kept in RAM only;
a new request replaces them, even if it fails. No links are followed on
page load, cancellation or a redirect response. Valid redirect targets
are selectable. Gemtext supports absolute URLs and same-origin relative
paths, dot segments and encoded queries; network-path references and
fragments are not supported. Gopher 0/1 entries preserve their selector,
host and port. Plain text (HTTPS, Gemini and Gopher) recognizes standalone
absolute supported URLs, not HTML anchors or arbitrary embedded URLs.
Only supported HTTPS (port 443, no query), Gemini and Gopher text URLs
are selectable; no HTTP downgrade, credentials, scripts or binaries.
All selected destinations pass the same protocol reader verification.


### Scheduler and session power examples

```text
schedule after 30 Stretch break
schedule every 60 3 Check notes
schedule hash 5 /NOTES.TXT
schedule list
schedule pause ID
schedule resume ID
schedule cancel ID
schedule clear
taskmgr
power status
power save
power normal
power off
```

Replace ID with the listed scheduler ID. Six RAM-only slots; intervals in
seconds, repeat count 1–64, hashes of existing absolute SD files up to 64 KiB.
Clear finished tasks to recover slots. No arbitrary commands or persistent
background execution. `power off` disables idle display policies, not the CPU.
A key wakes the dimmed display; profiles are session-only. For exact limits
and UI controls see [User Reference](USER_REFERENCE.md#task-scheduler-and-burrows-activity-70)
and [7.0 workflows](WORKFLOWS.md). For the authenticated host setup see
[Remote Console](SATCHEL7-REMOTE-CONSOLE.md).
