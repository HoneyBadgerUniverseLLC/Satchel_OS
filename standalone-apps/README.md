# Satchel/OS standalone BITE application collection

When a compatible app has been installed, launch Home or type its short name. All standalone applications work offline. They are separate native modules, not built into the 7.0 release UF2. Install only trusted, qualified builds. See [Satchel Depot](../docs/SATCHEL-DEPOT.md) and [SDK](../tools/sdk/README.md).

| Application | Purpose | Controls |
|---|---|---|
| RADIX | Unsigned 32-bit decimal, hex and binary conversion | D/H/B; Q exit |
| UNITDESK | Five fixed-point whole-unit conversions | 1–5; Q exit |
| DATEDESK | Signed elapsed-day interval, 1900–2099 | D; enter YYYYMMDD dates |
| RESISTOR | Four-band resistor decoder, multipliers 0–6 | R; three digits, then tolerance |
| FOCUS | Countdown 1–99 minutes; wraps safely across timer rollover | S; Space pause/resume; Q exit |
| WORKSHOP | Gear ratios and nominal metric spindle RPM (6.0 development) | G gear ratio, R RPM, Q exit |
| COMMANDR | Burrows Commander read-only dual-pane browser (6.0 prototype) | Tab pane, arrows/J/K move, Enter directory, Backspace parent, R refresh, Q exit |
| ZIPDESK | ZIP central-directory viewer (6.0 prototype) | L list archive, Q exit/cancel |
| COURIER | Original three-level graphical delivery puzzle | Arrows/WASD; R reset; Q exit |

UnitDesk estimates pounds, miles and US gallons using rounded conversion factors;
exact inches/mm and feet/cm conversions are also included. Resistor Desk is for
identification, not a substitute for measuring components or electrical safety
checks. Courier Trail uses 160×160 graphics.

Built-in applications: Burrows Micro, RASH, file browser, editors, notes, planner,
todo, journal, habits, bookmarks, calculator, clock, sprite editor, BASIC,
Tiny C, HB PILOT, Forth, terminal, hardware tools, package tools, graphical
TesseraGrid, HB Galaga and HB Tetris. See USER_GUIDE.md and COMMANDS.md for
the rest of the native command set. No legacy starter demos are included.

Trial qualification: the original six standalone applications compiled against the
unmodified ABI; functional scripted host tests under ASan/UBSan passed; each
BITE image is below the 16 KiB module arena. Physical keyboard, LCD and BITE loader acceptance is required for approving exact new builds. RADIX 1.0.0 is separately qualified and approved for Depot; see [provenance](../tools/hub/depot-packages/RADIX.md). This does not qualify every other standalone build.

## License
Copyright 2026 Honey Badger Universe LLC. All applications are GPL-3.0-only; see LICENSE. The external SDK and ABI retain MIT.

Workshop Desk uses whole positive inputs, rounds ratios to three decimals and RPM to a whole number. Calculations are mathematical only, not operating recommendations. The 6.0 app is not hardware qualified.

## Additional first-party application candidates

The separate `applications/first-party/` tree currently contains ASCII Chart (developer/reference utility), Morse Trainer (education/audio) and Typing Tutor (education/accessibility). These join the nine existing standalone applications in a 12-package candidate build. Candidate packages are generated into `build/depot-candidates/` with exact size and SHA-256 metadata. They are **not Depot-approved** and still require physical PicoCalc qualification, including audio verification for Morse Trainer.

## Legacy standalone file app prototypes

Build all nine BITE modules with
`sh standalone-apps/build-apps.sh tools/sdk /path/to/output`.
Run the file app host tests with `CC=clang sh standalone-apps/test-file-apps.sh`
(use `CC=/usr/bin/clang` on macOS if a different Clang is installed).
Install compiled modules only on a scratch SD card for physical testing.

- Commander uses the existing BITE directory-list API, independent panes,
  12 visible entries per pane, 128-byte paths using FAT aliases, a 4096-entry
  display cap per directory, selected file byte size and display-safe truncated
  long names. Directory enumeration itself is not interruptible by the app.
  Refresh manually after external SD changes. No copying, moving, deleting,
  file opening or writes in this prototype.
- ZIP Desk accepts classic single-disk ZIP files up to 4 MiB and up to 512
  directory entries, without an archive comment. Names are display-sanitized;
  the listing flags stored, deflate, encrypted or unknown methods. This is a
  central-directory inspector only, not payload verification. ZIP64, multi-disk,
  large and commented archives are unsupported. No decompression or extraction
  is performed; malformed input, cancellation and SD read failures close handles.
  Entries displayed before a detected parse error are not a validated listing.

Both apps are native read-only BITE prototypes using the existing ABI. On-device
keyboard, LCD, SD and native loader qualification remains pending. No firmware
changes are required by this milestone. Safe exclusive creation and verified
streaming copy/extraction will require additional design and tests.

## Native firmware file applications (6.0 onward)

The firmware commands `commander` and `zipdesk` (also Home launcher entries)
now provide the writable versions. Space marks up to 32 Commander items,
U clears marks, C/M copy or move marked files and directories (or the
cursor item) to the opposite pane after confirmation. Trees are bounded
to eight levels; files are compared before source deletion.
ZIP Desk L lists, X extracts one entry, C/S creates one compressed/stored
archive, B compresses multiple files by basename (dot ends input), and A
extracts all entries into a new directory, including safe nested names.
8 KiB per file, 12 KiB aggregate archive; listing allows 4 MiB. DEFLATE
supports stored, fixed and dynamic blocks; creation falls back to stored.
Unsupported: encryption, ZIP64, split disks, archive comments, data
descriptors, symlinks. No overwrite; partial output may remain on failure.
BITE builds remain read only to preserve the existing ABI. Host tests:
`CC=/usr/bin/clang sh standalone-apps/test-native-file-apps.sh`.

Streaming native ZIP options P/T/E add large single-file compression,
recursive directory archive creation, and complete extraction. The old
1 MiB/member, 4 MiB aggregate and 64-member caps have been removed.
Limits are 2 GiB minus 1 byte per file/archive, 65,534 classic ZIP members,
available SD space and 127-character safe relative names. Recursive
creation preserves paths relative to the chosen directory; choose an
archive outside the source tree. The archive's local headers serve as the
manifest; the browser pages through 12 entries with a bounded bitmap.
Both streaming paths are CRC-readback verified and never overwrite;
partial new output may remain on failure. The existing small operations
retain their limits and the portable BITE interface remains read-only.

Commander Z creates a streaming ZIP from the cursor or marked items in
the other pane; V/Enter browses a ZIP and X extracts marked members,
A extracts all, Enter marks a directory subtree. F filters by substring
or wildcard, D cycles file types, S searches descendants. Progress
indicators cover item counts and copy/verify/ZIP bytes. The archive
browser is a flat path list; no existing output is replaced. 6.0 only.
