# Satchel/OS 7.0 roadmap ideas

Recorded 2026-12-26. **Deferred concept only.** No development branch, code,
prototype, build, firmware flash, or release is authorized for 7.x at this
stage. Finish and qualify Satchel/OS 6.0 first; revisit scope with James's
approval after 6.0 is released. This is an ideas list, not a commitment.

## Release policy

James designated Satchel/OS 7.0 as the final major feature release
on 2026-12-26. After it is released, restrict the 7.x line to bug fixes,
security updates, reliability, compatibility and necessary corrections.
Use the plain Satchel/OS 7.0 name, without a subtitle.
Do not plan an 8.0 or further major feature expansion. This decision does
not authorize starting 7.x development before 6.0 is finished.

## Vision

- 5.x: mature standalone handheld operating system (maintenance only).
- 6.x: pocket productivity workstation; keep its existing roadmap intact.
- 7.x: Satchel/OS 7.0 — a connected, programmable pocket workstation
  that remains usable offline and recognizably Satchel.

## Candidate ideas

| Area | Potential scope |
| --- | --- |
| Burrows Commander II | Optional network panes, verified transfers and explicit synchronization; preview changes, protect existing files, offer cancellation and recovery. |
| HB Link expansion | Interoperate with Mac, PC, Mellivora/OS, Vega/OS and Gizmo/OS; agree on a small, versioned transfer protocol and exchange HB BASIC/PILOT programs and documents. Build on 6.x HB Link rather than duplicate it. |
| Satchel Navigator | Wireless-only, lightweight text web, Gopher and Gemini client, with bounded parsing and storage; extend 6.x Satchel Web. No JavaScript or tracking. Clearly distinguish encrypted and unencrypted protocols. |
| Task Scheduler | Local scheduled scripts, reminders, backups and data collection; permissions, bounded resource use and visible status, with no silent writes after SD errors. |
| HB Workbench | Integrated project browser, source editor, language interpreter and debugger; preserve draft recovery and existing command-line workflows. Extend the 6.x editor. |
| Package Center | Discover, install, update and remove BITE applications; validate package metadata, integrity and compatibility, with explicit confirmation and rollback. |
| Burrows Multitasking | Cooperative bounded background jobs and application switching; study memory/stack limits first. Do not promise preemptive multitasking, protected processes or desktop-class workloads. |
| Power Manager | Battery monitoring and conservative, board-supported clock and power profiles; preserve stability and avoid interference with SD, timing-sensitive peripherals or networking. |
| Remote Console | Opt-in, authenticated remote administration for wireless models, disabled by default; encrypted transport, no unauthenticated command execution or exposed credentials. |

## Design guardrails

- Preserve RASH, Burrows Micro, BITE/MAPP compatibility, documented user data
  formats, and the familiar keyboard-driven UI.
- Retain original Pico, Pico 2 and Pico 2 W support where practical; wireless
  features are gated by board capabilities. Core offline tools must not
  depend on an internet connection.
- Measure flash, heap/stack, battery, startup time, responsiveness, and SD
  reliability on physical hardware before accepting costly features.
- Prefer small independent increments, original implementations, and clear
  documentation over adding features for their own sake.
- No telemetry, tracking, unsolicited network services, or automatic
  destructive synchronization.
- Consider 6.x features (HB Link, Satchel Web, HB Editor) foundations that
  may be extended in 7.x; do not defer or change the approved 6.0 roadmap
  just because an expansion appears here.

## Revisit after 6.0

Once 6.0 is complete, review these ideas with James, rank by usefulness and
hardware feasibility, and choose a limited first milestone. Until then all
development effort stays focused on 6.0 completion and separate 5.x
maintenance only.
