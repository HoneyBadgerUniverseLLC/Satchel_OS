# Satchel/OS 6.0.0 — December 26, 2026

Satchel/OS 6 turns the PicoCalc into a more capable pocket workstation.

- Burrows Commander: dual panes, multiple selection, recursive copy/move and search.
- ZIP: stream compression and extraction; select entries, refuse collisions and unsafe paths.
- HB Editor: syntax highlighting, bounded undo/redo, search.
- HB GraphLab and Workshop Desk: scientific plotting and offline workshop calculations.
- Personal Records: expense, mileage and fuel tracking, with CSV export.
- Data Logger: bounded input sampling and CSV; never drives GPIO.
- Static display diagnostic patterns.
- Satchel Web: explicitly requested verified HTTPS text, RSS and Atom; Pico 2 W only.
- HB Link: streamed serial transfers, exclusive destinations, SHA-256 readback and cancellation.

## Installation and compatibility

Choose the UF2 matching Pico, Pico 2 or Pico 2 W. Back up your SD card
and the previous firmware first. Use the repository's installation guide
and preserve existing data. The 6.0.0 release is built and packaged from the 6.0 development line.
The 5.x release and main branch remain unchanged.

For Web, connect Wi-Fi, set the clock (ntp or date), and install the relevant
PEM root CA certificate at /CA.CRT (maximum 4096 bytes). Only explicit
HTTPS requests, simple URLs, and at most 8191 response bytes are supported.
Feed mode is a bounded title reader, not a general browser or full XML parser.
No script execution, accounts, cookie storage, automatic refresh or tracking.
The test hardware has the verified ISRG Root X1 certificate; it is not a full
Internet trust store. Do not indiscriminately install unverified certificates.

HB Link serial transfer size is bounded at 32 MiB; actual 5,120-byte physical
roundtrip and 33 KiB host sequence-wrap regression are verified, not full
32 MiB physical throughput. Legacy Wi-Fi relay retains its 4 KiB limit.
Data Logger requires a known free preconfigured input; no positive connected
GPIO test was performed. Media remains as in 5.x (MP3 and silent SMJ on
RP2350; no general MP4 decoder).

## Qualification

See [hardware qualification](../qualification/6.0-FILE-APPS-HARDWARE.md)
and [roadmap](../SATCHEL6-ROADMAP.md) for exact artifacts and limits.
Three firmware targets and the existing size gate passed. Physical Pico 2 W:
SD/file/ZIP, serial transfer, records persistence/export, safe GPIO refusal,
repeated boot smoke, real NTP/DNS/HTTPS text, RSS/Atom and HTTP error handling.
The file-app QA run used the earlier Alpha 4 test image; the revised normal
candidate was flashed and verified separately.

The final hardware candidate has 90,032 bytes free heap, stack high-water
7,668 of 16,384 bytes, zero open handles and no reported heap fragmentation.
Physical Pico/Pico 2 are build-qualified only. Owner confirmed the physical
Pico 2 W LCD, keyboard, arrows and Esc check on December 26. All three CI build
jobs, static analysis and quality passed. Owner authorized official release
after qualification. No 7.x development has begun.

## Assets and source

The three UF2 files are the qualified binaries (Pico 2 W is the exact flashed
image). The optional SD starter pack is media-free; keep existing SD files.
The separate BITE add-on includes the six original utilities and Workshop
Desk (host-tested/build-qualified; its physical loader/UI is not qualified
on 6.0). Commander and ZIP Desk are built into firmware; the read-only
BITE prototypes are not included.
Verify SHA256SUMS before flashing. Matching source, build/install instructions
and runtime notices are supplied in the source ZIP; see [Build source](BUILD-SOURCE.md).
