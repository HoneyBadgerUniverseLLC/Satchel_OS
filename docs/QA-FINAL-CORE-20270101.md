# Satchel/OS 7 core refactor qualification — 2027-01-01

**Local candidate only; not a release.** Existing 7.0.0 and earlier tags, firmware,
live installations, and original worktrees are preserved.

Base: `e9d5dc67ddebe460415e826b5ab29ccc058cdc39`
(develop/satchel-7.0). The isolated candidate incorporates the previously
uncommitted seven-module core refactor: shell variables, aliases, configuration
load/save, diagnostic ring, redirection capture, and tab rendering. It also fixes
strict compiler diagnostics in token validation, navigator URI recognition,
radio serialization and the Paint status buffer, and makes the sanitizer
allocator check portable without removing it. No new features or ABI changes.

## Automated evidence

- macOS Apple Clang, ASan + UBSan, strict warnings: **14,811 checks, 0 failures**.
- Linux aarch64 Debian GCC 14.2.0, ASan + UBSan, strict warnings: **14,811
  checks, 0 failures**. The source bind mount was read-only.
- ARM GNU Toolchain 14.3.Rel1 (GCC 14.3.1), existing SDK snapshot pinned to
  055ec2725b7ccdd0c648294d9abe7e48b17fafdc: Pico, Pico 2 and Pico 2 W UF2s
  built successfully. Exact SHA-256 sums accompany the archived artifacts.
- Headless simulator: 27 keyboard contract cases and valid plasma screenshot.
  SDL viewer: 7 cases. Host deployment, Hub, HB Link and file app tests passed.
- Size gate, documentation consistency and deterministic offline pack, command
  registry, license package and browser flasher checks passed.
- Git whitespace check passed.

## Size reference correction

The Pico and Pico 2 committed references were from v5.0.0; Pico 2 W was from
a 7.0 alpha. The original 7.0 baseline build archived on 2026-12-27 was
independently checked against all 275 tracked firmware/build inputs of
`e9d5dc6` (zero mismatches) and used ARM GNU 14.3.Rel1 plus the pinned SDK.
The candidate reference files now use those **pre-refactor** measurements;
the existing 5% + 2 KiB regression tolerance, flash/RAM budgets, and stack
reserve are unchanged.

| Target | Baseline flash | Candidate flash | Delta | Baseline static RAM | Candidate static RAM | Delta |
| --- | ---: | ---: | ---: | ---: | ---: | ---: |
| Pico | 471820 | 472524 | +704 | 194436 | 194436 | 0 |
| Pico 2 | 483268 | 483956 | +688 | 257596 | 257600 | +4 |
| Pico 2 W | 945648 | 946296 | +648 | 352664 | 352664 | 0 |

All three are within hard and same-source regression limits. The historical
references remain available in the original Git history.

## Remaining acceptance

- Scalar Soft **Clockwork PicoCalc Emulator**: exact Pico 2 W UF2, clean starter
  SD fixture, cold boot, keyboard/display, RASH variable/alias/config/redirect/
  Tab completion, Diagnostics, file round trip, restart, and network behavior
  where the emulator supports it. This is distinct from the native simulator.
  Licensed emulator installation/location has not yet been verified.
- Physical PicoCalc (Pico 2 W, serial 63809708A57E4F05): exact firmware and
  backed-up SD/flash acceptance pending. Prior 7.0 endurance evidence is not
  credited to this new candidate; do not disrupt PicoWare testing or overwrite
  the device without coordinating with James.
- Homebrew LLVM reports an existing unused Forth pen state warning; Apple
  Clang and GCC 14 both pass without weakening their warning gates. The
  slower emulated ARMv7 GCC 12 build timed out. Native x86 WSL qualification
  was not attempted after cross-device source transfer was blocked.
- Await James's release approval. No push, tag change, or publication.
