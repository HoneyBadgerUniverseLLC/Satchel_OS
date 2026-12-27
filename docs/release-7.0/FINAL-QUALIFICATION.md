# Satchel/OS 7.0.0 — final release qualification

Prepared December 27, 2026. Final release publication is pending owner
authorization; 6.0.0 remains the published stable release until then.

## Exact candidate

Retain all three UF2 files from firmware CI source commit
`33dd7cc5882aee9c7ac73b20a512335657c403fb`, unchanged from the public
[v7.0.0-beta.1 prerelease](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v7.0.0-beta.1).
No firmware source, flags or binaries changed after qualification.
The final source archive includes subsequent documentation, release
workflow guards and host-only regression source. The final release will
be packaged manually with matching source and toolchain archives.

- [Original build CI](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52146509217)
  and [original quality/static analysis](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52146512441):
  all five jobs passed.
- [Fresh Beta build CI](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52156589353)
  and [fresh quality/static analysis](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52156592805):
  all five jobs passed.
- Full local regression: 14,547 checks, zero failures. Additional
  deterministic 20,000-input network-parser ASan/UBSan regression passed.
- Exact Pico 2 W Alpha qualification and owner-confirmed physical LCD,
  keyboard, power and final cold boot passed. Beta repeat-use regression
  passed three rounds; all 253 SD files (13,357,652 bytes) readable.
- Latest physical read-only health check: firmware build 17:41:34 UTC,
  uptime 1,157 s, free heap 83,496 (minimum 68,680), zero fragmentation,
  stack high-water 7,664 / 16,384 bytes, zero open handles, keyboard zero
  failed polls/recoveries, valid SD mount, no tasks/reminders, temporary
  CA absent and original CA retained. No SD writes.
- No new Beta issue reports; the single open media issue predates 7.0.
  GitHub showed zero Beta asset downloads at the follow-up. This is a
  short internal Beta qualification, not evidence of overnight or
  independent community testing.

See [Alpha hardware evidence](../qualification/7.0-ALPHA-HARDWARE.md),
[Beta regression](../qualification/7.0-BETA.md) and
[original CI UF2 checksums](33dd7cc-SHA256SUMS).

## Release boundaries

Pico and Pico 2 passed build and size checks only; Pico 2 W was
physically tested. Depot public entry services are not deployed and its
approved manifest is empty. Wi-Fi/network features require Pico 2 W.
No general remote shell, persistent/preemptive multitasking or CPU
power scaling is implied.

Release-ready for the qualified scope, with no known release blockers.
Do not silently replace Beta files, tag or publish without authorization,
or merge into main or 6.x as part of this preparation. The final stable
release will end planned major feature development; maintenance as needed.
