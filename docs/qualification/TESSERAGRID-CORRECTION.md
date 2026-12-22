# TesseraGrid corrective maintenance candidate

Base: Satchel/OS v4.0.1, d0562d9d686ccf13ab7e28aba685de709f23fdc8.
Embedded engine: HBU TesseraGrid canonical Pico port, c60754b93504add504222f3ce0d7e8c99bc91940, MIT license preserved separately.
The old text Life command and user-facing legacy sample catalog are replaced/removed. Internal SDK and test sources remain.
The graphical adapter uses a 64×64 packed grid, native LCD cell updates, three binary rules, fixed/wrap edges, editing, stepping, patterns, speed control and bounded repeat tracking. Repeat tracking covers four frames and displacements of one cell per wrap axis; a missed repeat does not prove nonperiodicity.
Physical display, keyboard and firmware acceptance are required before release. No installed retail card or prior release modified.

Added eight centered patterns, custom B/S masks, deterministic random replay, checksum-validated versioned SD bookmark with explicit replacement confirmation, arrow keys and lifecycle coverage. FAT mount now distinguishes partition read failure from unsupported geometry and rejects underflow/overflow before accepting a BPB. The first sanitized candidate passed 11,262 checks; these follow-up changes require a fresh run. No release or hardware test claim.

Follow-up sanitized host qualification: 11,540 checks, zero failures (Clang 19.1.7; version-matched compiler-rt isolated job; ASan and UBSan enabled). Documentation and registry checks passed. Firmware and hardware acceptance still pending.

Physical qualification of the 4.0.1 correction (Dec 21): all 11,540 sanitized host checks passed; all three firmware builds succeeded. The Pico 2 W image was flashed and read-back verified. Native TesseraGrid, HB Galaga and HB Tetris launched and returned to RASH; the arcade games reported scores. A photograph confirmed the 240×240 rendered grid, both footer lines and OS status bar are fully visible. One warm boot exhibited keyboard/battery communication failures and an SD first-attempt error; after power cycling, two controller self-tests reported zero failed polls and battery 100%. The SD mounted on retry. No claim of permanent elimination of the transient controller fault. 4.0.2 release version requires requalification of the versioned artifacts before publication.
