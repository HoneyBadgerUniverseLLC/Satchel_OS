# Satchel/OS 7.0 — Beta preparation

December 27, 2026. Qualified for the 7.0 Beta prerelease; stable 6.x remains unchanged.

## Candidate

- Firmware source: `33dd7cc5882aee9c7ac73b20a512335657c403fb`.
- [Firmware CI](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52146509217)
  and [quality/static analysis](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/runs/52146512441): all five jobs passed.
- Physical PicoCalc Pico 2 W UF2 SHA-256:
  `4709e795c73529eb950ef0730fdfba54ba544715bc8f34075ea18253ef1cebfa`.
- All three CI archives independently checksum-verified; staged UF2s
  and [original CI filenames/checksums](33dd7cc-SHA256SUMS) verified. Release assets are renamed copies, not rebuilds.
- Evidence-only documentation commits do not change the candidate firmware.
  Pico and Pico 2 are build/size tested, not asserted physically qualified.
- Full portable regression: 14,547 checks, zero failures, plus the
  complete simulator, host interoperability, package, file/ZIP and
  command/quality suite.

## Qualification scope

| Feature | Evidence |
| --- | --- |
| HB Workbench | Browse, edit, in-memory run/step and byte-preserving return |
| Commander II / HB Link | 64-entry inventories, verified missing-file sync, conflict protection |
| Navigator | HTTPS, Gopher and Gemini text, selectable links, verified TLS and rejection paths |
| Depot | Offline and HTTPS lifecycle, digest/ABI refusal and cleanup; private retro entry prototypes only |
| Scheduler / Burrows | RAM-only reminders and read-only SHA-256; cooperative servicing and pause/resume/cancel |
| Power Manager | Controller-reported dim/restore, off/normal/save and fixed clock; owner confirmed physical dim/wake and keyboard |
| Remote Console | Actual authenticated TLS diagnostics and negative tests; temporary CA removed |
| Storage | Full SD file readability on the exact candidate before temporary CA testing |

Earlier milestones passed on their respective Alpha candidates; the final
candidate re-exercises its changed paths and shared network transport.
See [hardware evidence](../qualification/7.0-ALPHA-HARDWARE.md) for exact
source revisions, test scope, cleanup and remaining limitations.

## Known limitations and release policy

- No public Depot entry deployment; the approved package manifest is
  currently empty. The human-facing prototypes are LAN-only; verified
  HTTPS is the on-device delivery transport.
- Remote Console only permits numeric diagnostics with local approval,
  a dedicated CA and short-lived pairing; no general-purpose remote
  shell or automatic connection.
- Task Scheduler is cooperative and RAM-only, not persistent or
  preemptive. Power Manager changes session display policy, not CPU
  voltage/clock or radio/SD power.
- Owner confirmed physical dim/wake and keyboard separately from USB-driven
  and controller-reported checks; final firmware cold boot passed.
- Final major line: no new feature roadmap beyond 7.0. Beta focuses on
  defects, compatibility and reliability. Preserve 6.x as maintenance.
- Owner authorized the 7.0 Beta prerelease after the final cold boot. No merge or stable release.

## Final checks

Final post-CA regression passed on the exact CI firmware. Full SD readability
scan: 253 files, 13,357,652 bytes (identical pre-test totals), 99.41 seconds.
No temporary CA, synthetic task, pending reminder or open file handle remained.
Heap: 83,496 bytes free (43,624 minimum), zero fragmentation; stack high-water
7,972 / 16,384 bytes. Keyboard controller reported zero failed polls and
recoveries. Original CA retained, normal display profile restored, Wi-Fi
disconnected. Owner-confirmed physical dim/wake and keyboard passed on the
earlier Power Manager candidate. On 2026-12-27 the owner disconnected USB and
performed a physical cold boot; exact candidate build 17:41:34 UTC reported
53 seconds uptime (previous observation 2,275 seconds), initialized SD with
valid boot signature and mounted FAT geometry, keyboard zero failed polls
and recoveries, normal display policy at 128/255 with reset counters, free
heap 83,496 bytes (zero fragmentation), stack high-water 5,644 / 16,384 bytes,
and zero open handles. Original CA present, temporary CA absent, no RAM tasks
or reminders, Wi-Fi disconnected. Final cold boot PASS. The PicoCalc
qualification gate is complete; the owner authorized Beta publication.
