# Satchel/OS 6 development roadmap

Established 2026-12-26 from 5.x main at fe418ee382fbf4671d8d4b961185f98a7b3e09ff.
Development takes place on develop/satchel-6.0. Main/5.x receive only bug fixes
and necessary corrections. No feature backports, tags, releases, flashing or
ABI breaks without owner approval. Keep the stable 5.0.0 artifacts intact.

## Planned work

| Area | Scope and qualification |
| --- | --- |
| Burrows Commander | Independent dual-pane file browser; begin read-only with bounded directory enumeration, then reuse verified copy/trash operations; preserve file paths and cancellation. |
| Archive Manager | ZIP list, extract and create; check path traversal, bounds, CRC, free space, collisions and interrupted writes; no overwrites by default. |
| HB Editor | Syntax highlighting for BASIC, Tiny C, Forth, PILOT; bounded undo/redo and search; preserve draft recovery. |
| Satchel Web | Pico 2 W opt-in text and RSS/Atom reader; verified HTTPS, bounded parsing/cache, no JS, credentials or tracking. |
| HB Link | Explicit approved transfer of larger files, chunking, digest/readback, cancellation, recovery and bounded storage. |
| HB GraphLab | Scientific math and interactive 2D plotting; wireframe 3D only after budget measurements. |
| Workshop Desk | Offline BITE calculations; start with gear ratio and nominal metric spindle RPM from user-supplied inputs; no machine settings recommendations. |
| Data Logger | Explicit hardware pin checks, bounded samples, CSV, no unattended writes after SD failure. |
| Personal utilities | Offline expense, mileage and fuel records; non-overwriting CSV export. |
| Display diagnostics | Static patterns and dead-pixel inspection; no rapid flashing. |

Prioritize independent, original implementations in the existing RASH, Burrows
Micro and BITE architecture. Ideas came from public feature descriptions of
[jblanked/Picoware](https://github.com/jblanked/Picoware),
[MicroBrowser](https://github.com/C0n57an71n/MicroBrowser) and
[PicoWare Tools](https://github.com/LannMan/PicoWare-Tools); no upstream code,
artwork or UI copied. Continue reviewing community projects for useful gaps.

Preserve all three boards, user data, legacy MAPP and BITE interfaces.
Networking remains hardware-gated; evaluate RAM, flash, stack, SD and latency.
Build and test host code and all firmware targets before release; physical
tests must use scratch SD cards and exact candidate artifacts. Record missing
checks honestly and obtain James's approval before release.

The version in firmware remains the 5.0.0 baseline until the first integrated
6.0 prerelease versioning pass; the branch is not a released build.

## Initial development evidence — 2026-12-26

Workshop Desk implemented as APP_KIND 7 without firmware or ABI changes.
Apple Clang 21 ASan/UBSan host application tests passed for all seven
standalone apps (19 scripted runs, three solved Courier levels). ARM
Cortex-M0+ builds and BITE header/arena checks passed for all seven; WORKSHOP
uses 1,064 bytes of a 16,384-byte arena. Boundary, invalid, zero and nonnumeric
inputs tested. The initial non-system Clang host run timed out; the Apple
Clang rerun passed. SDK linker emitted the existing RWX segment warnings.
No physical PicoCalc, full firmware rebuild or release qualification was
performed. The 5.x checkout and releases were not modified.

## File management milestone 1 — 2026-12-26

- Burrows Commander (COMMANDR.bite): read-only dual-pane browser prototype,
  independent path and selection, page window, refresh and selected-file size.
- ZIP Desk (ZIPDESK.bite): bounds-checked, two-pass ZIP central directory
  inspection, 4 MiB/512 entries, classic single-disk with no archive comment,
  display-safe names, compression markers, cancel/close handling. No payload
  CRC validation or writes. No compression/extraction support yet.

Mac Studio: 19 new scripted ASan/UBSan cases passed (three Commander,
16 ZIP). The original 19 application cases also passed; all nine ARM BITE
builds/header arena checks passed. COMMANDR 2,964 bytes, ZIPDESK 2,012 bytes,
both below the 16 KiB arena. The initial ARM build needed the SDK's existing
-fno-jump-tables workaround; normal linker RWX warnings remain. Physical
PicoCalc, firmware builds, loader and SD-card tests have not been run.
See standalone-apps/README.md for reproduction and restrictions.

Next: integrate Commander with a tested non-overwriting verified copy/move
path; design and test ZIP local/central record agreement, CRC and exclusive
staging before enabling stored extraction or creation. Add DEFLATE only
after measured memory and throughput checks. Never auto-extract.
