# Satchel/OS 6 development roadmap

Established 2026-12-26 from 5.x main at fe418ee382fbf4671d8d4b961185f98a7b3e09ff.
Development takes place on develop/satchel-6.0. Main/5.x receive only bug fixes
and necessary corrections. No feature backports, tags, releases, flashing or
ABI breaks without owner approval. Keep the stable 5.0.0 artifacts intact.

Future 7.x ideas are recorded in [SATCHEL7-IDEAS.md](SATCHEL7-IDEAS.md).
They are deferred until 6.0 is finished and released; no 7.x development.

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

The integrated development firmware identifies as 6.0.0 (the build system requires
a numeric version). This branch is a development candidate, not a released build.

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

## File management milestone 2 — native 6.0 integration

The built-in RASH commands and Home launcher entries **commander** and
**zipdesk** add write operations without extending the published BITE ABI.
Standalone COMMANDR/ZIPDESK BITE modules remain the read-only prototypes.

- Commander C copies and M moves one regular file to the opposite pane after
  confirmation. It preserves supported long names, refuses an existing
  destination, streams in chunks, compares the two files byte-for-byte, and
  removes a move source only after successful verification. Directory moves
  are out of scope. Cancellation or I/O failure may leave a new destination to
  inspect; a failed source removal retains the already verified destination.
- ZIP Desk L lists up to 4 MiB/512 entries; X extracts one numbered regular
  entry to an explicitly chosen new absolute output path; C creates a
  single-file ZIP with fixed-Huffman LZ compression (stored fallback when not
  smaller); S creates a stored single-file ZIP. Write operations are capped at
  8 KiB uncompressed per file and 12 KiB archive, allocating at most 20 KiB
  for input/output buffers and failing cleanly if RAM is unavailable.
- Reader supports stored and DEFLATE stored/fixed/dynamic blocks. It requires
  matching central/local records, bounded lengths and matching CRC-32
  before writing. Reject ZIP64, split disks, archive comments, encrypted or
  data-descriptor entries, unsafe names, symlinks and directories. No archive
  path is used to construct a destination. All new files are created
  exclusively, then read back against the verified bytes; no overwrite option.
- This is not a full multi-file archiver or large-file streaming inflater.
  Untrusted archive bytes are never executed. Power-loss and real SD
  interruption still require physical qualification, and readback failures
  can leave incomplete new outputs for inspection.

### Milestone 2 qualification — 2026-12-26

- On Mac Studio with Apple Clang 21 ASan/UBSan: 13,864 host checks (0 failures),
  all 19 previous file-app cases, 82 ZIP codec interoperability/rejection
  cases (including Python zlib raw fixed/dynamic/stored streams and Python
  zipfile validation of created files), 7 native UI cases, and the original
  19 standalone application cases passed. All nine BITE modules packed and
  passed header/arena checks. Command registry documentation coverage passed.
- All three firmware UF2 targets built with Arm GNU Toolchain 14.3.Rel1 and
  pinned Pico SDK 055ec2725b7ccdd0c648294d9abe7e48b17fafdc. The initial
  Homebrew toolchain lacked Newlib; switching toolchains resolved the build
  without modifying installations.
- Commander allocates pane storage only while running. Removed ZIP persistent
  scratch buffer; saved 4,740 bytes static RAM relative to initial integrated
  build. ZIP write path allocates up to 20 KiB heap while active.
- Same-toolchain comparison to archived, untouched 5.x main fe418ee:

| Board | 5.x flash | 6.0 flash | delta | 5.x static RAM | 6.0 static RAM | delta |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Pico | 445012 | 454620 | 9608 | 192136 | 192284 | 148 |
| Pico 2 | 454852 | 464132 | 9280 | 255296 | 255444 | 148 |
| Pico 2 W | 878872 | 888264 | 9392 | 343188 | 343336 | 148 |

All values are bytes. Physical flash/RAM budgets pass; link-time heap is
48,828 / 247,228 / 158,168 bytes respectively, not measured free heap.
The historical size-gate baselines reference Pico/OS 3.2: Pico fails the old
text/BSS regression tolerance and Pico 2 fails old text tolerance; Pico 2 W
passes. Do not weaken or silently refresh the baseline. This is development
only, not release qualified. No firmware flashed, no physical SD, LCD, keys,
real-time performance, heap/stack high-water, or power-loss tests performed.

## File management milestone 3 — marked transfers and batch ZIP

- Commander: Space marks up to 32 entries per pane, including directories;
  U clears. C/M transfers marks or the active cursor item, stops at first
  failure, and reports completed items. Recursive copies use verified
  readback, with an eight-directory-level bound. FAT cluster identity
  checks reject destinations inside the source even via case or 8.3 aliases.
  Once all files are verified, a move removes the source tree; deletion
  failure may leave a partial source but the full verified copy remains.
- ZIP Desk B adds multiple regular source files by basename, refusing
  duplicate case-insensitive names. A prevalidates all payloads/CRCs and
  paths, then extracts into an exclusively created root, preserving safe
  nested paths and empty directories. X continues to accept a single file.
  No existing output is overwritten. Failure after output begins may leave
  a partial new directory. The 8 KiB per-file / 12 KiB aggregate archive
  limits remain; batch creation uses under 29 KiB of buffer heap and
  extraction 20 KiB. Creation does not yet recurse into source directories.
- This remains 6.0 development; physical SD card, keyboard, RAM high-water,
  cancellation and power-loss qualification still required.

### Milestone 3 qualification — 2026-12-26

Mac Studio host checks: 13,889 / zero failures; all prior 19 file-app
cases, 82 ZIP codec cases and 20 native UI cases passed under ASan/UBSan.
Coverage includes scrolling marks, recursive move/copy, alias self-copy
refusal, cancellation, write failure, multi-entry Python ZIP interchange,
empty directories, traversal and bad CRC rejection, duplicate basename,
existing destination and aggregate archive limit. All three UF2s built;
command registry coverage passed. Size gate retains the historical Pico
text/BSS and Pico 2 text regression warnings. Physical budgets pass:
Pico 458508 flash / 192284 static RAM; Pico 2 467988 / 255444; Pico 2 W
895768 / 343336 (bytes). No baseline updates or hardware flashing.

## File management milestone 4 — streaming ZIP

- P compresses a large single file; T archives directory contents with
  relative paths and explicit empty subdirectories; E extracts a complete
  archive to a newly created root. Existing C/S/B/X/A remain available for
  bounded small archives.
- Streaming limits: 1 MiB/member, 4 MiB aggregate uncompressed, 64
  entries, eight directory levels in archive creation, 4 MiB + 64 KiB
  aggregate archive. No ZIP64 or data descriptors; compression measures
  CRC/length first then emits classic headers and deterministically
  compresses in 4 KiB independent blocks with valid DEFLATE alignment,
  falling back to STORE when the whole compressed stream is not smaller.
- Streaming extraction with full 32 KiB history supports stored, fixed and
  dynamic DEFLATE. Before creating output, validate every central/local
  record name, size, type, path and payload CRC. Exclusive output creation
  and final sequential CRC/length readback; cancellation and disk errors
  can leave partial new output. At most 36 KiB explicit streaming
  extraction buffer heap; runtime available heap is still unmeasured.
- FAT16/32 seek supports back/forward and EOF; new internal file helpers
  do not extend the BITE ABI. Creation uses append-based I/O, so throughput
  on real SD cards needs qualification. No flash or release.

### Milestone 4 qualification — 2026-12-26

Mac Studio Apple Clang ASan/UBSan: 13,921 core checks, zero failures;
19 legacy file-app cases, 82 codec interoperability/rejection cases,
20 existing native UI cases and 14 streaming UI cases passed. Python
zipfile round trips included mixed stored/compressed block streams,
incompressible STORE fallback, long-distance dynamic DEFLATE across
history wraps, nested directories, empty entries, CRC/path/symlink
rejection, limits, cancellation and destination collisions. FAT16/32
seek checks passed. Command registry coverage passed. All three UF2
variants built with the pinned SDK and Arm GNU Toolchain 14.3.Rel1.
Flash/static RAM bytes: Pico 464580/192284; Pico 2 473908/255444;
Pico 2 W 901680/343336. All physical budgets pass. The unchanged
historical size gate still flags Pico text/BSS and Pico 2 text; Pico 2 W
passes. No hardware tests or flashing; 6.0 development only.

## File management milestone 5 — integrated Commander

- Z packs marked items or cursor file/directory into a new ZIP in the
  opposite pane. V/Enter browses validated ZIP headers in a scrollable
  path list. Space marks entries, Enter marks a directory subtree, U
  clears, X extracts marked/cursor entries, A extracts all. Output is
  a new directory in the opposite pane. Verify selected payloads before
  creating output and verify readback; never overwrite. Partial new
  output may remain on I/O error or cancellation. Streaming bounds apply.
- F case-insensitive substring or wildcard name/alias filter, D cycles
  All/Files/Dirs/ZIP. S recursive search, bounded to 64 results, 4096
  entries and eight directory levels; Enter locates result with alias
  filter. Filter changes clear marks. Search reports partial results.
- Byte-based progress for file copy, readback, measurement, compression,
  inflate/CRC and verification; top-level batch item counts. Pane
  allocations are suspended during ZIP workflows, then restored with
  paths/filter/type but cleared selections, to avoid exceeding Pico
  link-time heap. The browser releases member metadata before allocating
  the 36 KiB inflate buffer. BITE ABI remains unchanged.

### Milestone 5 qualification

Mac Studio Apple Clang ASan/UBSan: 13,927 core checks with zero failures,
19 legacy file-app cases, 82 ZIP codec cases, 20 native UI cases, 14
streaming cases, eight integrated Commander scenarios passed. Integrated
cases cover multi-selection ZIP creation, directory archive creation,
selective nested extraction, all-member extraction, subtree marking,
existing output refusal, recursive search and wildcard/type filtering.
Copy/verify progress callbacks tested. Registry checks and all three
firmware builds passed. Flash/static RAM bytes: Pico 469884/192284;
Pico 2 479132/255444; Pico 2 W 906984/343336. Physical budgets pass;
historical size gate unchanged (Pico text/BSS, Pico 2 text regression;
Pico 2 W passes). Original Pico link-time heap 48,780 bytes; runtime
heap, LCD layout, keyboard and real SD performance remain unqualified.
No flash or release.


## File management milestone 6 — scalable recursive ZIP streams

- Remove the artificial 1 MiB/member, 4 MiB aggregate and 64-entry caps.
  Classic ZIP still has a 65,534-member limit and the native signed-size
  interface bounds a file or archive to 2 GiB minus 1 byte. Extraction
  is constrained by actual SD free space, not a fixed aggregate quota.
- Iterative directory traversal supports nesting within the 127-character
  safe ZIP-relative-path bound. ZIP creation measures each source, then
  streams its local header/payload in bounded 4 KiB chunks. Replays the
  local records to write the central directory without a RAM manifest.
  Recursive destinations must be outside the source tree. The browser
  retains twelve records and a selection bitmap (at most 8 KiB).
- An internal generation-checked FAT append cursor avoids walking the
  whole output chain for every 4 KiB write. Existing offset verification
  and final CRC/size readback remain; no BITE ABI change.
- Host ASan/UBSan regression coverage: files greater than 2 MiB, aggregate
  archive greater than 4 MiB, 95 entries, 12 nested levels, selective
  extraction at entry 75, and refusal to archive into the source tree.
  FAT append tests check empty-file append, partial sectors, wrong offset,
  generation invalidation, and byte-for-byte readback.
- Real SD throughput and sustained memory qualification are still pending
  on hardware; the preceding PicoCalc candidate booted but SD ACMD41
  timed out. No 5.x changes, release, or new hardware flash.

Milestone 6 host qualification: 13,940 core checks, zero failures;
82 ZIP codec, 20 native file-app UI, 18 streaming and 9 integrated
Commander scenarios, and all legacy file-app checks passed. All three
UF2 builds succeeded; command registry coverage passed. Linked
text/BSS bytes: Pico 471308/192572, Pico 2 480516/255732, Pico 2 W
911784/343652 (QA-enabled build). The prior historical size-regression
gate has not been rebaselined. Physical SD/heap qualification remains open.

## HB Editor milestone — 2026-12-26

The LCD editor automatically uses theme-aware lexical colors for BASIC,
Tiny C/C headers, Forth and PILOT source suffixes. Plain text remains
uncolored. Ctrl+T toggles coloring for the session. The cursor cell cache
includes its color so edits and horizontal scrolling cannot leave stale
colors. The lexer has no allocations, does not change document content,
and carries Tiny C block comments through vertical scrolling. It is not
an exhaustive parser. Existing single-edit reversible undo/redo, search,
atomic save and draft/session recovery remain unchanged. The cache adds
800 bytes of dynamic memory (40 x 20 cells, one extra byte per cell).

Host ASan/UBSan 13,998 checks (39 additional lexical checks), zero failures;
format checks on clang-format 19 and 23 and portable clang-tidy 19 passed.
All three normal firmware targets built. Flash/static RAM, in bytes:
Pico 473308/192572; Pico 2 482668/255732; Pico 2 W 910520/343628.
All physical budgets pass; unchanged historical size gate still reports
Pico text/BSS and Pico 2 text regressions. No threshold changes. Exact
normal Pico 2 W UF2 SHA-256:
`1202f96ac032be3a26f0d729a665a4f11bab3f7ec663818c159d5f81cf6cf652`.
It has not yet been flashed; manual LCD, key, scrolling, recovery and
normal-image boot smoke remain pending. The earlier two QA-enabled
file-app hardware passes do not qualify this new editor image. No changes
to 5.x, no release, and no 7.x development.

## GraphLab, LCD diagnostics and size milestone — 2026-12-26

HB GraphLab provides an independent bounded decimal expression evaluator
with X, pi, e, arithmetic, parentheses and radians-based sin/cos/tan,
sqrt/log/exp/abs. It rejects unknown names, nonfinite results and excessive
nesting. The 160x160 plot supports bounded pan and zoom, y-range auto
scaling, omitted invalid samples, reset and exit. Legacy integer plot/graph
remains unchanged. Wireframe 3D deferred until measured need/budget.
Diagnostics now offers manual white/black/RGB and grid patterns, one
explicit choice at a time with no timed transitions or rapid flashing.
Both features have physical USB-control-flow smoke evidence, not manual
visual validation. Existing BITE interfaces intact.

All three firmware builds pass; final text/BSS bytes are Pico
461212/192564, Pico 2 472828/255724, Pico 2 W 900648/343616.
The unchanged gate passes against independently rebuilt 5.0.0 release
baselines. See size evidence and hardware qualification notes. 14,020
host checks and all file-app regressions pass. Linux analyzer previously
flagged seven path copies; now use bounded copies with explicit sizes.
CI rerun required. Satchel Web, larger HB Link transfers, Data Logger
and offline expense/mileage/fuel records remain open 6.0 milestones.

## Personal records and Data Logger milestone — 2026-12-26

Personal records store dated expenses (USD), mileage (miles) and fuel
(US gallons/USD) in a bounded local CSV. Validate calendar dates, decimal
precision, safe ASCII notes and every existing row before mutation. Use
atomic replacement for existing records and exclusive creation for new
records/exports; malformed or unrelated files are not overwritten.
First implementation uses explicit US units, no accounts or networking.

Data Logger captures 1–64 digital samples at 100–5000 ms intervals,
records actual elapsed time and requires a free GPIO already configured
as SIO input. It never claims, drives or changes pin mode. User cancellation
discards the in-memory capture. Only after completion does it attempt a
single exclusive CSV creation, with no unattended retries after SD failure.
Analog logging is not implied; physical connected-input tests remain open.

Host ASan/UBSan 14,062 checks passed; format, registry and documentation
checks pass. All three normal firmware builds and unchanged size gate pass
against reproduced 5.0.0 baselines. Text/BSS bytes:
Pico 464468/192564, Pico 2 476124/255724, Pico 2 W 903936/343616.
Normal Pico 2 W UF2 SHA-256:
c3dbb5bf54a7277ee06b3ca351118e4bba60cfb34c85762911886adb62ff2777.
This latest image requires its own hardware tests; no real personal records
were created on the hardware card. Satchel Web and larger verified HB Link
transfers remain planned. No 7.x development or 5.x changes.

## Web and HB Link development candidate — 2026-12-26

- Satchel Web adds explicit web text/feed commands (Pico 2 W only),
  HTTPS with the existing RTC/PEM certificate requirements, an 8191-byte
  RAM-only body limit, simple RSS/Atom titles (16 x 120 characters), and no
  credentials, query parameters, scripts, redirect following, external
  entities, cookies or background traffic. HTTPS now rejects non-200
  responses and bounds header accumulation and elapsed reads.
  This is a deliberately limited reader; full XML, HTML and compressed or
  chunked HTTP response support are not claimed.
- HB Link's local serial host companion streams YMODEM packets in both
  directions (1..32 MiB upload, bounded download), checks SHA-256 and SD
  readback for uploads, publishes verified downloads exclusively from a
  private staging file, and offers optional independently known SHA-256
  verification. Cancellation attempts to restore the prompt. Legacy Wi-Fi
  relay files remain limited to 4096 bytes; its separate relay is not
  changed.
- Linux suspicious-string-compare warning addressed using explicit
  memcmp != 0 at the records header check. The Alpha 4 file hardware sweep
  completed successfully (large ZIP roundtrip, collision rejection, zero
  handle leak).

Host 14,062 checks passed; expanded HB Link regression includes 33 KiB
sequence wrap, SHA mismatch, non-overwrite and mocked upload/readback.
Hub and native file app tests passed. Command registry/documentation and
format checks pass. All three Release builds and the unchanged size gate
passed: Pico 464468/192564, Pico 2 476124/255724, Pico 2 W 905496/345664
(text/BSS). Pico 2 W normal UF2 SHA-256:
1a8a2132ea3ad62fdec03a847c8f3a7f0b3b118de0df0a7ddfb504251badf8bc.
Flashed/readback verified on the physical PicoCalc; four standard smoke
checks including sdcheck passed. Remaining network/transfer qualification,
records safe mutation, connected GPIO, LCD and physical keyboard checks
are open. No release, tag, 5.x or 7.x change.

### Network and serial hardware checkpoint

The exact normal candidate passed a 5,120-byte HB Link USB serial upload,
on-card SHA-256 readback and independent byte-for-byte retrieval using
/QA6N005/LINK.BIN. Final heap 90,064 bytes (same minimum), stack
7,924/16,384 bytes, zero system/MAPP handles. Wi-Fi connected and Web
rejected prohibited URL forms. No /CA.CRT provisioned; authenticated
HTTPS text/feed fetch still requires hardware qualification. Records
and logger help passed; write/GPIO and manual LCD/key tests remain open.
See the hardware qualification log for the artifact and digest.

### December 26 final hardware qualification checkpoint

Installed verified ISRG Root X1 at /CA.CRT and verified exact bytes.
Personal Records invalid-input, all three kinds, list, exclusive CSV
export, readback and synthetic-root cleanup PASS. Logger reserved-pin
refusal PASS, no positive-input test per owner direction. Initial network
reachability failed despite associated Wi-Fi; corrected asynchronous DNS
callback lifetime and added opt-in diagnostic stages, built and flashed
the revised candidate. Fresh connection resolved DNS and authentic
HTTPS text returned the precise fixture with successful certificate
verification. Fixed the HB Link split DNS-arrow prompt misinterpretation.
All targets remain within unchanged limits. Live feed/status rerun,
manual LCD/key and full 32 MiB physical serial throughput remain
open; see qualification evidence. No release or changes to main/5.x.

#### Final Web hardware rerun

PASS: NTP, DNS, verified HTTPS text, RSS and Atom titles, and non-200
rejection following successful certificate verification. Final heap
90,032 bytes, stack 7,668/16,384, no open handles. See exact candidate
and trust-anchor evidence in the qualification log. Remaining release
checks: revised CI and manual LCD/key acceptance; 32 MiB is a bounded
protocol limit, not a physically qualified throughput claim. Positive
GPIO sampling was explicitly deferred by the owner. No release published.

## 6.0 release qualification — 2026-12-26

Final source commit 520c126: build run 52060114032 (all three boards) and quality run 52060116813 (analysis and quality) passed. James confirmed the physical LCD/keyboard check and authorized official 6.0.0 release after final checks. Pico 2 W exact UF2 preserved; Pico and Pico 2 build-qualified only. Manual GPIO positive sample deferred; tested reserved-pin refusal and serial transfer limits documented in the release notes. Main/5.x unchanged.
