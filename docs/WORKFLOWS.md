# Satchel/OS 7 — practical workflows

[Handbook](HANDBOOK.md) · [User Reference](USER_REFERENCE.md) · [Commands](COMMANDS.md)

These workflows apply to the released Satchel/OS 7.0.0. Use a backed-up SD
card and fresh, uniquely named test files and directories. Never replace
personal files just to follow an example. Commands are entered at RASH
unless the text explicitly says to use a host terminal or an app menu.
A USB serial console is optional.

## 1. Make a small personal workstation

At RASH, run `startx`. In Burrows Micro, B opens the file browser, H the
launcher, F Quick Launch, Tab recent applications and A the activity
screen. Esc returns to RASH. Recent apps are reopened, not suspended
processes. Use `home` or `palette` to search.
Run `control` for display, audio and preferences, then Save and close to
commit; immediate Wi-Fi actions are not rolled back by Cancel.

Start a note with `edit -f /NOTES.TXT` if that file is new, or choose a new
name. Ctrl+S saves, Ctrl+X exits; `recent` reopens a recent document.
Use `todo`, `planner`, `journal`, `habits` and `bookmarks` for local
organization. `prefs` can enable optional plaintext draft recovery;
do not enable it for sensitive work. Save and copy important data off-device.

## 2. HB Workbench and the editor

Make sure `/WORK` exists (or create a fresh project folder). Enter
`hbwork /WORK`. Move with arrows; Enter or E edits a source file,
N creates a new file without replacing one, V views, Esc/Q returns.
Create a new `COUNT.BAS`, and in the full-screen editor enter:

```basic
10 PRINT "COUNT"
20 FOR A = 1 TO 5
30 PRINT A
40 NEXT A
50 END
```

Ctrl+R runs the current in-memory buffer; it does not implicitly save it.
Ctrl+Q opens the step debugger for supported sources. Enter advances, C
continues, Q stops. Ctrl+S saves and Ctrl+X leaves the editor. From RASH,
`basic /WORK/COUNT.BAS` runs the saved file. For Tiny C, Forth, HB PILOT
and native BITE development, see [Programming on the PicoCalc](PROGRAMMING.md).
The separate `workbench` / `hw` commands remain hardware tools.

## 3. Commander and ZIP Desk

Prepare two separate, backed-up folders with a few non-sensitive test
files. Run `commander`. Tab switches panes; arrows/J/K select, Enter opens
a directory, Backspace goes up. Space marks up to 32 entries; U clears marks.
C copies and M moves to the opposite pane after confirmation. Each file
is verified; directory moves delete the source only after the entire
tree is copied and verified. Existing destinations are not overwritten.
Use Q/Esc to cancel; inspect partial output before retrying.

Z creates a ZIP in the opposite pane. Select a ZIP and press V or Enter to
browse members. Space marks members, Enter on a directory marks descendants,
X extracts marked members to a new directory, A extracts all.
The native `zipdesk` app offers L list, X extract one, C/S compressed/stored
one-file creation, B several files, A extract all; P/T/E are streaming
single-file creation, recursive creation and extraction. Prefer streaming
for large archives. Place a new archive outside the source tree, plan
free space and keep unique safe output paths. Header listing alone does
not prove payload integrity. ZIP64, encrypted, multipart archives and
symlinks are not supported. See the [full file-tool reference](USER_REFERENCE.md)
for small-codec and streaming limitations and failure behavior.

## 4. Verified HB Link file exchange and Commander II

The USB serial HB Link transport works on all supported boards. On a host
with Python 3 and pyserial use the exact device port; see [HB Link](HB-LINK.md)
for the serial transfer command syntax, transfer caps, independent readback
and collision refusal. Do not use a serial terminal concurrently.

Wireless Commander II requires Pico 2 W on a trusted private LAN.
It is a distinct command from the local dual-pane Commander. Prepare
an otherwise unused host share (a regular directory on a filesystem with
hard-link support), a separate SD folder such as /SYNC, and test files
with canonical 8.3 names. After connecting Wi-Fi, on the host:

```sh
python3 tools/hb-link/hblink.py serve-sync ./share --bind 192.168.1.20
```

Substitute the host's private IPv4 address and the printed port/room code.
On PicoCalc:

```text
commander2 192.168.1.20:8765/h/ROOM /SYNC
```

The room placeholder is not literal. Select P pull, U push or S sync
missing files in both directions; inspect the preview, then Y to confirm.
Enter/Esc leaves the preview unchanged. Same-name/different-content
conflicts are never overwritten, renamed or deleted. Maximum 64 regular
files per folder and 32 KiB per file, including empty/binary files; flat
directories only. Completed verified copies remain after cancellation or
failure; refresh the preview before retrying. Do not edit either directory
or remount during a comparison/transfer. HTTP is unencrypted and the
room token is not strong authentication; use non-sensitive files only,
never expose this relay publicly.

## 5. Task Scheduler and Burrows activity

The scheduler is separate from legacy `remind`, background copy and NTP.
It has six RAM-only slots, including finished slots. The following
commands are safe with ordinary data; replace the delay or filename as
needed. /NOTES.TXT must already exist for the hash example.

```text
schedule after 30 Stretch break
schedule every 60 3 Check your notes
schedule hash 5 /NOTES.TXT
schedule list
taskmgr
```

In Task Manager (also A in Burrows), arrows or J/K select, P pauses/resumes,
C cancels, X clears completed slots, Esc exits. At RASH use
`schedule pause ID`, `schedule resume ID`, `schedule cancel ID` and
`schedule clear` with the actual task ID. Scheduler IDs differ from those
of legacy reminders; do not use `kill ID` for a scheduled task.

Delay/interval: 1–86400 seconds, repeat count 1–64, printable text 1–47
characters. Hashes are read-only, maximum 64 KiB and an absolute path
up to 95 printable ASCII characters; a filesystem write/remount/read
failure aborts a hash. Compare its SHA-256 against a known-good value.
Tasks advance cooperatively at safe points; foreground apps may delay
them. No arbitrary background commands, persistent queues, or preemptive
multitasking. Reboot clears the scheduler.

## 6. Power Manager

```text
power status
power save
power normal
power off
```

Profiles control session-only idle display policies. Save and normal set
different idle dim intervals; off disables idle dim/screensaver, **not**
the computer. Check `power status` for current timings, backlight,
controller, clock and dim/restore counters. Press a key to wake a dim
display. RASH, Burrows and Task Manager have idle dim; screensaver is
shell-only. CPU clock is fixed; there is no CPU voltage scaling or radio/SD
power switching. `sleep` is display-off wake-on-key; `sleep MS` sleeps
for milliseconds in scripts. `shutdown` flushes state/halt before
physically switching off. Save work first.

## 7. Connect to Wi-Fi and use Navigator (Pico 2 W)

A newly installed board may need [Wi-Fi provisioning](WIFI.md). Connect
with `wifi once` for a temporary session or `wifi connect` to save a
network. Check `wifi status`, run `ntp`, then `date`. Use a trusted
PEM CA file at /CA.CRT for HTTPS, obtained through a trusted channel.
No certificate bypass. Network commands may reconnect to a saved network.

Open a **known text resource** (substitute your own trusted hosts and paths):

```text
navigator https://example.org/text.txt
navigator gopher://HOST:PORT/1
navigator gemini://HOST/path
```

These are example addresses, not guaranteed resources. Gopher is plaintext
and limited to text/menu types 0/1. Gemini uses hostname and certificate
verification, /GEMINI.CRT if present else /CA.CRT; no automatic TOFU. It
accepts text/gemini and text/plain, and manual encoded queries. HTTPS is
port 443, no query or credentials. The reader is bounded ASCII-safe text
(8191-byte response), not HTML/CSS rendering, JavaScript, general downloads
or web forms. No sensitive input over Gopher.

After a page, `navigator links` opens the list with Up/Down and Enter.
Review the destination and confirm Y; Esc cancels. `navigator list`
prints numbered destinations; `navigator N` explicitly follows a selected
number. At most 12 valid links are retained in RAM; each new request
replaces them. Redirects are never followed silently. For feed titles
use `web feed HTTPS_URL`. See [Commands](COMMANDS.md) for exact constraints.

## 8. Install an approved application with Satchel Depot (Pico 2 W)

The human entry points are Telnet and Gopher for discovery, authenticated
FTPS for submission. The public retro host is not yet deployed. HTTPS is
the verified machine delivery mechanism, not a storefront. On a connected
PicoCalc with a valid clock, trusted /CA.CRT, and usable SD storage:

```text
mpkg repo https://raw.githubusercontent.com/HoneyBadgerUniverseLLC/Satchel_OS/develop/satchel-7.0/tools/hub/depot-approved.json
depot refresh
depot
```

If you already use another repository, note the existing configuration
before changing it. Depot shows a locally selected/cached approved index.
Enter opens details, I installs, U updates, R removes, Esc returns.
Read provenance and trust confirmation; native BITE runs with firmware
privileges, not in a sandbox. Installation never launches the application.
Use its short name or Home only after reviewing trust. `depot installed`
and `depot verify` show tracked files and SHA-256 verification.
An unmanaged destination, modified file or unresolved staged copy is
refused; never erase an existing file merely to install. See
[Depot policy and maintainer instructions](SATCHEL-DEPOT.md).
The approved manifest is mutable by the maintainer; package URLs are
immutable commit-pinned and checked against exact sizes and digests.

## 9. Authenticated Remote Console (Pico 2 W)

Remote Console is not Telnet and not a general remote shell. An operator
on a trusted LAN starts a dedicated, short-lived host session with a
certificate and key matching the host identity. Install the trusted PEM
CA at /RCON.CRT separately from /CA.CRT; verify clock and Wi-Fi.
The [Remote Console guide](SATCHEL7-REMOTE-CONSOLE.md) gives the exact host
command and protocol. At RASH enter `rconsole https://HOST:PORT` with the
actual private host address, review the endpoint, press Y, and type the
masked one-session pairing token provided by the host. Do not place the
token in a file, command line, log or public message. Only INFO, POWER,
JOBS and STOP are allowed, with bounded numeric reports. Esc/Ctrl-C
cancels; there is no listener on the PicoCalc, no arbitrary remote
commands or persistent remote credentials. Do not port-forward it.

## 10. Personal records, plotting and input logging

Use `records list`; expense, mileage and fuel examples are in the
[User Reference](USER_REFERENCE.md). Data is local /HBREC.CSV; export
to a new file and archive it before it fills. Use `graphlab EXPR` for
scientific plotting and `workshop` only if the corresponding utility is
installed (see native app collection documentation). Workshop calculations
are informational, not equipment operating instructions.

`hw pins` shows GPIO ownership. `logger GP COUNT MS /NEW.CSV` samples an
already configured free digital input, never claiming pins. Test only
with known compatible isolated input hardware; do not assume any pin is
safe to drive or connect. Reserved pins are refused.

## 11. Finish a session and report a problem

Save documents, copy important files to another device, verify any
transfers, then use `shutdown` before powering off. `sysinfo`,
`kbdtest`, `sdcheck` and `diagnostics show` are useful read-only
checks. `sdcheck full` reads files but does not repair FAT or replace
backups. Review an exported diagnostic report before sharing.
See [Troubleshooting](TROUBLESHOOTING.md) for a safe diagnosis sequence.
