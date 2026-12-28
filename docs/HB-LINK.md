# HB Link — live PicoCalc connectivity on Satchel/OS 7

HB Link is an optional local-first host companion for Satchel/OS. A PicoCalc remains a fully independent computer; neither HB Link nor HB Continuum is required. No account, network service, telemetry or automatic synchronization is involved.

## Historical physical proof of concept — 29 November 2026

Hardware: Clockwork PicoCalc with Raspberry Pi Pico 2 (RP2350), Satchel/OS v2.7.0 hardware-review firmware, Mac host, USB-to-UART console at 115200 baud.

Demonstrated without firmware replacement or SD removal:

- Host-to-device shell command: `version`, returning the actual Satchel/OS version and build date.
- Device-to-host YMODEM transfer of `/bifdiag.bas` (423 bytes).
- Byte-for-byte comparison with an existing host backup: identical; SHA-256 `17b011e3cec634e54d7fcb7db79723992a7157ab6ddbf0bda9b82f426558fb11`.
- Host-to-device YMODEM transfer of a new 33-byte test file, followed by a device-to-host retrieval and successful exact byte comparison.
- Both directions used the existing firmware transfer implementation and returned to the shell.

These results demonstrate a working serial development and data-preservation channel. They do not establish interoperability with every terminal program, every board or every file size.

## Install and use

From the repository root (macOS/Linux):

```sh
python3 -m venv tools/hb-link/.venv
tools/hb-link/.venv/bin/pip install -r tools/hb-link/requirements.txt
tools/hb-link/.venv/bin/python tools/hb-link/hblink.py ports
```

Use the actual serial device name from your host. In the examples below, substitute your port for the hardware-test port:

```sh
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 exec version
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 shell
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 diagnose
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 get /bifdiag.bas backup.bas
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 put local.bas /NEW.BAS
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 archive /bifdiag.bas ./preservation
```

Activate the virtual environment before using the abbreviated `python` commands. Exit the command-oriented shell with `:quit`. Close other serial terminal programs first. Uploads require a new destination; downloads refuse to overwrite local files. The `usb` transport option uses the firmware merged stdio wrapper and worked over the USB-to-UART cable. HB Link deliberately paces command and packet bytes for this firmware. Windows support and other serial configurations remain unverified.

## Optional Continuum bridge

The archive command creates a timestamped directory with the received original and a JSON manifest containing its remote path, UTC capture time, byte length and SHA-256 digest. This bundle is portable independently of Continuum. With a separate Continuum installation, users may explicitly import the bundle using its documented object-ingestion command:

```sh
python3 dispatch.py --archive ~/HB_Continuum_Archive objects ingest /path/to/preservation --kind export
```

The archive command and end-to-end Continuum ingestion have not yet been physically validated. No automatic ingest or modification of existing Continuum archives is performed.

## Arcade and extensibility

Historical development milestone: HB Tetris and HB Galaga were new graphical firmware applications. Both compile for Pico 2; the existing 1,594 host checks pass. Physical gameplay is not yet verified. The existing SDK supports native relocatable .mapp executables and indexed graphics; the next milestone is delivering standalone games through HB Link, without reflashing.

ZMODEM, resumable transfers, standalone app deployment, cross-platform qualification, session logging and further integration are future work, not claims about the current release. Native modules are not sandboxed; install only trusted code.

## Opt-in screen capture

`hbcapture` is an explicit firmware shell command that streams one versioned
snapshot of the LCD text-cell grid over the serial console. Nothing is sent
unless the command is invoked; there is no background screen stream, timer or
automatic upload. The capture command is available on every board over the
existing USB/UART console, not just Wi-Fi builds, and does not require a
mounted SD card: the hardware/CDC operations are bound during early boot,
before FAT probing.

Capture the current screen from the host as a PNG:

```sh
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 capture screen.png
python tools/hb-link/hblink.py --port /dev/cu.usbserial-11220 capture screen.png --timeout 20
```

The host requests one snapshot, validates a 24-byte big-endian header and a
4-byte payload CRC-32, renders the 8x16 cell glyphs and RGB666 colours, and
writes the PNG atomically. Existing destinations are refused before the
capture request is sent. Wire format version 1 uses magic `HBSN`, kind `1`
(glyph cells), bounds of 40x20 cells (320x320 pixels), and 22 bytes per cell
(16-byte glyph bitmap plus foreground and background RGB666). Header and
payload CRCs, bounded geometry and bounded preamble scanning reject
corruption, wrong versions and noise. On timeout, corruption or disconnect the
host does not write a partial file; it cancels an in-flight frame with Ctrl-C
(or drains a rejected complete frame) and drains the shell prompt so a later
capture can retry. `make hblink-test` covers the protocol, rendering, PNG
output, timeout, corruption, disconnect and recovery against synthetic streams.

The text-cell grid tracks each cell's character, foreground and background
through scrolling and cursor erase/redraw, including a reserved status row:
clear/scroll operations leave that row's stored cells untouched when the
status bar is reserved, and the status bar itself is captured as ordinary
text cells. The host waits for the shell prompt to end with `>`; the default
`<path> > ` prompt and `PROMPT='%c> '` meet this, while a custom `PROMPT` that
does not end in `>` times out and is recovered with Ctrl-C.

Limitations: the snapshot covers the LCD text-cell layer (shell text and UI
cells drawn through the cell buffer). The blinking terminal cursor is an
overlay drawn after the cell; capture records the stored cell glyph and
colours, not the cursor pixels, so a frame captured while the block or
underscore cursor is visible at one cell may differ from the panel at that
instant. Apps that draw arbitrary pixels directly to the panel or through
`.mapp` graphics surfaces are not captured. On Pico SDK stdio, `putchar_raw`
returns the character even when a USB CDC host has stopped reading and the
driver has discarded output after its timeout, so the firmware cannot report
mid-stream USB disconnects; the host detects truncation through its timeout
and CRCs. The screen may contain sensitive text, so run capture only over a
trusted local connection. Bounded frame deltas and an interactive desktop
viewer remain future work. This development addition is host-tested and
build-tested; real PicoCalc serial capture has not yet been physically
qualified.

**Integration without dependency:** users choose whether to connect, transfer, or archive. Each component remains useful on its own.

## 6.0 serial transfer update

The optional host companion streams YMODEM packets in both directions up
to 32 MiB (128-byte paced upload; 128/1024-byte download). Uploads reserve
a new FAT file using the existing firmware receiver, hash the transmitted
bytes and explicitly retrieve the saved file for SHA-256 and size verification.
Downloads stage and verify on the host, then publish exclusively; existing
files are never replaced. The optional get --sha256 HEX checks an independently
known digest. Broken transfers send a cancellation and attempt to regain the
shell prompt; interrupted uploads may require inspecting the new destination
before retry. Host filesystems without hard-link support fail closed rather
than risk a partial destination. No background transfer or automatic sync.
The existing small trusted-LAN relay protocol is unchanged.

## Catalog v1 and Commander II read-only preview

The existing serial/room-file tools remain compatible. This new optional host
command publishes an immutable metadata snapshot from a directory **you explicitly
select**. It does not serve file contents or execute commands. Use a scratch
folder with at most 16 regular files, canonical ASCII FAT 8.3 names (case
normalized), and at most 4096 bytes per file. Empty files are supported; nested
directories are ignored. Unsupported regular files, aliases, duplicates,
symlinks, excessive entries and read errors reject the entire snapshot.
Keep sensitive filenames out of the selected folder.

    python3 tools/hb-link/hblink.py catalog ./share
    python3 tools/hb-link/hblink.py serve-catalog ./share --bind 192.168.1.20

Replace the example IP with the host's actual private IPv4 address; without
`--bind`, the service listens only on loopback. The host prints a fresh room
URL. On a connected Pico 2 W (no service starts on the Pico):

    hbcat 192.168.1.20:8765/h/ROOM
    commander2 192.168.1.20:8765/h/ROOM /SYNC

Replace ROOM with the printed 16-digit token and /SYNC with the explicit SD
directory. The scrollable comparison has local and remote filename columns;
SAME means identical size and SHA-256, DIFFERENT means content/size differs,
LOCAL means local only, REMOTE means remote only. Arrows scroll; Enter or Esc
closes the preview. No action writes, deletes, renames or transfers files.
The snapshot is not live: stop (Ctrl+C) and restart the host to refresh it.
If a directory contains unsupported files, move/copy eligible test files to
a dedicated folder yourself; Commander II will not silently hide files.

Wire format: ASCII HTTP GET /h/ROOM/catalog/v1, body starts with HBLINK 1 and
LF, one uppercase NAME SIZE lowercase-SHA256 line per file (single spaces,
canonical decimal size), followed by END and LF. Unknown versions, duplicates,
invalid sizes, missing terminator and extra bytes are rejected. Keep this on a
trusted LAN: HTTP is unencrypted; the room token limits casual discovery, not
authentication. No file content, credentials, or automatic synchronization
are part of this milestone. Pico and Pico 2 retain their serial HB Link
capabilities; Wi-Fi catalog commands are Pico 2 W only.

## Satchel/OS 7.0: v2 verified transfers and missing-file sync

A separate, opt-in command enables **new-file-only** writes into one
explicitly chosen host directory:

    python3 tools/hb-link/hblink.py serve-sync ./share --bind 192.168.1.20

Use a dedicated backed-up folder, substitute the actual private IPv4 address,
and copy the printed room URL to the connected Pico 2 W:

    commander2 192.168.1.20:8765/h/ROOM /SYNC

The v2 limits are 64 regular files per folder and 32 KiB per file, including
empty/binary files. Canonical 8.3 names, explicit flat directories, no
recursion or symlinks, and refusal of unsupported files still apply.
The older `serve-catalog` and v1 read-only preview keep their original
limits and behavior; serial HB Link is unchanged.

In Commander II, use the arrows to inspect the comparison. P pulls missing
host files to SD, U pushes missing SD files to the host, S copies missing
files in both directions. Enter/Esc leaves the preview unchanged. Review
the totals, then press Y to confirm (any other key cancels). If a catalog
changes while the preview is open or either destination would exceed 64
entries, the plan is refused. CONFLICT entries (same name, different bytes)
are never overwritten, renamed or deleted. Esc/Q/Ctrl-C stops between
files; completed verified copies remain. Refresh the preview before
retrying a canceled, failed, or interrupted operation.

Wire v2: GET /h/ROOM/catalog/v2 yields HBLINK 2, canonical
NAME SIZE SHA256 lines, and END. GET /h/ROOM/sync/v2/file/NAME/SHA256
returns the exact previewed bytes, or fails if they changed.
POST to the same digest-bound path with an explicit Content-Length and byte
body creates a missing file only; the acknowledgement is OK SHA256 followed
by LF. Firmware accepts complete HTTP 200 responses with a single matching
Content-Length and validates length and SHA-256. It verifies downloads
*before* exclusive FAT creation and hashes the saved file again. It
rehashes upload sources before sending; on the host, bytes are checked,
staged, flushed, read back and published using an exclusive hard link.
Use a host filesystem that supports hard links. No deletes, replacement,
or automatic rollback of completed copies. After a transport error, the
peer may have successfully published the file before the acknowledgement
was lost; inspect both folders and refresh. A host crash may leave a
.hblink- temporary file; inspect/recover it manually before retrying.
FAT power-loss atomicity is not promised; keep backups.

HTTP is unencrypted and the room token is not strong authentication.
Use a private, trusted LAN and non-sensitive data only. The host listens
on loopback unless an explicit private IPv4 is supplied; stop with Ctrl+C.
No service starts on the Pico, and no directory outside the chosen folder
is intended to be shared. Do not edit either folder or remount/remove the
SD card during a sync. These are the released protocol limits, not unlimited transfer capability.
Verified transfers and synchronization were physically tested on Pico 2 W;
see [7.0 Alpha hardware evidence](qualification/7.0-ALPHA-HARDWARE.md)
and [final qualification](release-7.0/FINAL-QUALIFICATION.md).
