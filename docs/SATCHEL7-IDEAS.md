# Satchel/OS 7.0 roadmap ideas (historical)

> Historical development record. 7.0.0 was released on December 27, 2026; see [release history](RELEASE-HISTORY.md). The dated proposals, authorization state and interim test results below are retained as originally recorded.

Recorded 2026-12-26. James authorized 7.0 development after the official 6.0.0 release. Work is isolated on `develop/satchel-7.0` from tag `v6.0.0` (6998f519c128ab12bbe4f6710b73309a10cb25de). Keep 6.x bug-fix-only. Each milestone requires qualification; no 7.0 release or physical flash has been authorized.

## Release policy

James designated Satchel/OS 7.0 as the final major feature release
on 2026-12-26. After it is released, restrict the 7.x line to bug fixes,
security updates, reliability, compatibility and necessary corrections.
Use the plain Satchel/OS 7.0 name, without a subtitle.
Do not plan an 8.0 or further major feature expansion. 6.0 has been released; development is now authorized.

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
| Satchel Depot | Discover, install, update and remove curated BITE applications; validate package metadata, integrity and compatibility, with explicit confirmation and rollback. Simple submission queue, maintainer review, optional isolated FTPS drop-off. |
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

## Development sequence

1. HB Workbench: source-focused project browsing, editing, run/step; low-risk offline foundation.
2. HB Link and Commander II: versioned interoperability and preview-only sync planning before any writes.
3. Navigator and Satchel Depot: bounded, explicitly invoked networking and verified packages; preserve offline use.
4. Task Scheduler and Burrows cooperative switching: bounded scheduling, explicit permissions and resource measurement.
5. Power Manager and Remote Console: assess board support, authenticated opt-in networking, and hardware safety before implementation.

### Milestone 1 — HB Workbench

`hbwork [DIR]` opens the existing paged directory browser in source-only mode. Enter/E opens the full-screen editor, N exclusively creates a new source file in the current folder, V views, Esc/Q exits and restores the shell's previous working directory. Source types are BASIC, Tiny C, Forth and HB PILOT; long names are used where safe, otherwise the validated 8.3 alias is used. No file deletion, hex editing, or folder creation in this mode. It is a project navigation convenience, not a code sandbox.

Ctrl+R runs an in-memory copy of the buffer; Ctrl+Q single-steps using the existing debugger; Enter advances, C continues, Q stops. Never automatically executes a file or saves an edited buffer to run it. Existing `workbench` hardware command remains unchanged. Multi-file project metadata and additional debugger tooling are later work.

Initial local qualification (December 26, 2026): 14,107 host sanitizer checks, zero failures; complete quality suite (simulator, package/Hub, HB Link, file/ZIP apps), formatting, registry coverage and licensing/installer checks passed. All three ARM firmware builds passed the unchanged size gate:

| Target | Flash used (bytes) | Static RAM used (bytes) |
| --- | ---: | ---: |
| Pico | 465,908 | 192,636 |
| Pico 2 | 477,460 | 255,796 |
| Pico 2 W | 907,840 | 345,768 |

Physical on-device HB Workbench/browser and shortcut acceptance remain pending. The 6.0 firmware remains installed; no 7.0 UF2 has been flashed, tagged or released. GitHub build and quality workflows will qualify this development commit separately.

### Milestone 2 — HB Link catalog v1 and Commander II (first increment)

Implemented a versioned, bounded, read-only HTTP catalog for explicitly selected
host folders and Pico 2 W `hbcat` / `commander2` commands. The latter compares an
explicit SD folder against the host snapshot using file size and SHA-256; a
scrollable local/remote preview distinguishes identical, differing and one-sided
entries. No file writes, transfer, deletion, scheduling or remote execution.
Host tools work without a serial port; legacy HB Link remains unchanged.
Flat 8.3 names, 16 files, 4 KiB/file; unsupported entries reject the entire
snapshot rather than give a misleading partial comparison. Trusted private-LAN
HTTP only; default host bind is loopback. Verified transfers, approvals and
recovery remain future increments, as do physical Pico 2 W acceptance tests.

Local qualification: all three ARM targets and unchanged flash/RAM budgets
passed; 14,107 host sanitizer checks with zero failures; full quality suite
including legacy HB Link, ZIP/file apps, simulator and Hub; new host-to-C
catalog wire-format and loopback-only HTTP tests; formatting and portable
static analysis passed. Workbench string-copy diagnostic corrected and tested.
Full firmware static analysis remains a GitHub CI gate. No 7.0 hardware
flashing or release has occurred.

### Milestone 2 — verified sync increment

HB Link catalog v2 and Commander II now support up to 64 files per explicit
flat folder, 32 KiB per file. The opt-in host `serve-sync` service supports
digest-bound GET and POST, exclusive host creation after staged readback,
and the old v1 service is still read-only. Commander II provides P pull,
U push, or S both with an explicit confirmation and refreshed plan; copies
only missing files, verifies before creation and after local readback, skips
conflicts, and stops on cancellation/error. Completed copies remain; never
replace/delete, and refresh on lost acknowledgements. Limits, unencrypted
trusted LAN, hard-link host requirement and FAT recovery are documented.
Physical Pico 2 W acceptance is still required before declaring the milestone
qualified on hardware.

Local qualification (December 27): all three ARM builds and unchanged
size limits passed (Pico 465,916 flash / 192,636 static RAM; Pico 2
477,468 / 255,796; Pico 2 W 916,688 / 345,768 bytes).
14,107 host sanitizer checks, zero failures; complete quality suite,
formatting, command documentation/installer checks, portable analysis
and v2 loopback integration passed. The previous Linux analysis
failure (unbounded strcpy in the catalog parser) was corrected; full
firmware analysis is gated by the next GitHub quality run.
No 7.0 firmware flashed or release made.


### Milestone 3 — Navigator and Satchel Depot, first increment

Navigator wraps the existing verified HTTPS text reader and adds explicitly
unencrypted Gopher text/menu requests with a strict URL parser, bounded
selector, response limit and deadline. Gemini, link navigation and further
protocol testing are pending; no automatic requests or credentials.

James selected **Satchel Depot** as the app store name. Initial keyboard
browser reuses the BITE package manager and Hub index, supports offline
catalogue browsing, details, explicit install/update/remove, and protects
unmanaged/modified destinations. [Submission and curation policy](SATCHEL-DEPOT.md)
keeps third-party uploads separate from exact approved builds. No public
store endpoint exists yet. Physical testing of this increment awaits CI.

Local qualification (December 27): 14,142 host sanitizer checks, zero
failures, complete quality suite, command coverage, formatting and all
three firmware builds and unchanged size gates passed. Final flash/static
RAM bytes: Pico 465,988/192,636; Pico 2 477,532/255,796; Pico 2 W
921,256/345,768. Local clang-tidy was unavailable; GitHub build/quality
and full static analysis remain gates. The previous Alpha passed three
additional read-only physical reuse checks; Navigator and Depot have not
been flashed or tested on hardware. A separate opt-in LAN-only FTPS
prototype passed synthetic upload and rejection qualification; no public
deployment, catalog approval or release.

James decided Telnet, Gopher and FTPS are the only human-facing Depot
entry points. No web storefront or GitHub submission route. Certificate-
verified HTTPS remains the on-device delivery transport behind the scenes.

### Alpha qualification update — December 27

The earlier milestone notes above are historical. Alpha 1 hardware passed
Workbench and Commander II verified two-way sync, including 64-entry
inventory and safe boundary refusal. Alpha 2 CI build and static analysis
passed; its verified Pico 2 W firmware is installed and Navigator Gopher/
HTTPS plus the offline Depot BITE install/update/verify/remove lifecycle
passed on hardware. See [hardware qualification](qualification/7.0-ALPHA-HARDWARE.md)
for exact evidence and remaining gates. No 7.0 release or merge; 6.x remains
maintenance-only. The Depot retro-entry services are still LAN prototypes.
Gemini, further Navigator navigation, online curated package delivery and
the later roadmap milestones remain development/qualification work.

### Alpha update — Depot online delivery

The real approved 7.0 manifest is available for certificate-verified
machine delivery. Alpha 2 passed cache readback, HTTPS install, update,
wrong SHA/unsupported ABI refusal preserving original bytes, invalid
catalogue refusal, plain HTTP refusal, approved empty manifest refresh,
removal and cleanup on the physical Pico 2 W. See the hardware
qualification log and [Depot instructions](SATCHEL-DEPOT.md). The
upgrade artifact label correction is under separate CI qualification.
No approved packages have been submitted/published.

### Alpha update — Navigator Gemini

Navigator now supports bounded, explicitly invoked Gemini text reads over
certificate-verified TLS. The optional /GEMINI.CRT trust anchor replaces
/CA.CRT only for Gemini; no automatic trust-on-first-use, redirects,
credentials, or binary downloads. A complete authenticated TLS close is
required and both status metadata and the 8 KiB response are bounded.
Numbered links, an arrow-key LCD menu, relative Gemtext paths, Gopher
menu links and standalone text URLs are implemented; hardware qualification
of the new navigation UI is pending. Encoded non-sensitive queries remain
explicit. The physical Pico 2 W passed verified Gemini
text retrieval, status handling, malformed/oversized response refusal and
TLS truncation rejection. The temporary test trust anchor was verified
and removed, and HTTPS/Gopher regressions passed. See the hardware
qualification log; this is not a release gate for the remaining roadmap.

### Alpha update — selectable Navigator links

The Pico 2 W passed the complete USB-driven Gopher, HTTPS and Gemini
selectable-link matrix on the CI-verified `39ee23e` build. This includes
deliberate confirmation/cancellation, relative paths and queries,
explicit redirects, twelve-link bounds, malformed responses and stale
link refusal. The temporarily faulted keyboard controller recovered;
physical-key/LCD observation, repeated cold boots and full SD integrity
remain separate gates. See the hardware qualification log. No release.

### Alpha update — full SD check

The same installed CI-verified Navigator candidate completed the full
read-only SD file walk: 253 files and 13,357,646 bytes readable in
97.80 seconds. Post-scan SD/keyboard/heap/handle checks were clean.
Repeated physical cold boots and owner-observed input/display remain
separate gates.

### Alpha update — cold boots and physical controls

The current CI-verified Pico 2 W candidate has completed the full SD
readability test and two confirmed physical cold boots. Both mounted
FAT automatically at 2.523 seconds, with zero keyboard errors, successful
Wi-Fi reconnection and clean diagnostics. James confirmed LCD and
physical keyboard tests on the second cold boot. These close the
outstanding checks for this candidate, not qualification of future
roadmap additions or a final release. The intermittent peripheral
fault's root cause is still unconfirmed.


### Milestone 4 — first Task Scheduler / Burrows activity increment

Added six volatile scheduler slots for one-shot and finite recurring
reminders and delayed read-only SHA-256 jobs (64 KiB/file, one 512-byte
read per service turn, round-robin). Explicit controls pause, resume,
cancel and clear terminal tasks; writes, remounts and read errors fail
hashes closed. RASH, idle Burrows Micro and its A activity screen share
the queue; the existing opt-in editor service hook also advances it.
The earlier reminder, copy and NTP commands remain compatible.
No arbitrary script dispatch, persistent schedules, unattended writes,
background GPIO or suspended foreground app contexts in this increment.
Those are separate scope and resource gates.

Local qualification: 14,427 ASan/UBSan host checks, zero failures;
complete quality suite, portable clang-tidy, formatting, installer and
starter-pack checks passed. Apple Clang ASan stalled before main on this
host; LLVM 23 succeeded with a local-only suppression for its new
unused-but-set-global diagnostic in the unchanged Forth code. CI flags
are unchanged. Local ARM toolchain lacks newlib headers/libraries;
exact three-target builds, size gates and full static analysis subsequently
passed in CI on `289702c`. The verified Pico 2 W artifact was flashed
and passed USB-driven on-device queue limits, reminder controls, two
cooperative background hashes, Burrows A/Task Manager controls, SD
remount rejection and final diagnostics. Owner-observed Task Manager
LCD/physical keys remain pending. See the
[hardware qualification](qualification/7.0-ALPHA-HARDWARE.md).
No release or tag; 6.x unchanged.

### Milestone 5 — Power Manager, first increment

The existing session-only `power save|normal|off` choices now also
control idle dimming in Burrows Micro and Task Manager, with
`power` / `power status` reporting battery/controller state, the
profile, actual fixed CPU clock and GUI LCD dim/restore request counts.
Save dims after 15 s, normal after 60 s, off disables automatic dimming.
The shell retains its existing screensaver at three times the delay.
GUI idle dimming never increases the current brightness and skips
a controller reporting a fault. A successful or partial dim attempt
is paired with a single restoration request on the first input,
before that input is handled. Scheduler safe points remain active.

No live CPU/voltage changes, radio shutdown, deep sleep, SD power
cycling, predicted battery runtime or settings writes. The 133 MHz
RP2040 / 150 MHz RP2350 boot clocks preserve existing peripheral timing;
neither battery savings nor display appearance are inferred from
controller requests alone. This increment is gated by CI and real
backlight/keyboard, scheduler and fixed-clock regression tests.

### Milestone 5 — Remote Console, protocol foundation

See [Remote Console design and gate](SATCHEL7-REMOTE-CONSOLE.md).
Staged a host-tested strictly bounded read-only operation codec, not a
network service. Remote Console stays unavailable until authenticated
transport, locally approved sessions, cancellation and fault/heap tests
are implemented and qualified.

Local qualification: 14,517 host ASan/UBSan checks, zero failures,
including GUI idle/wake/profile tests and exact Remote Console frame
refusals. Complete quality suite, formatting, registry, installer and
starter-pack checks passed. Local LLVM 23 wrapper suppresses only the
previously documented unused-but-set-global warning in unchanged Forth
code; CI flags have not changed. The new protocol codec passed a targeted
clang-tidy rerun after explicit comparison/evaluation-order corrections.
Exact three-target firmware size/CI and physical Power Manager acceptance
remain gates. The earlier installed scheduler candidate separately passed
the full SD readability scan and idle Task Manager reminder/hash test.

### Milestone 5 — authenticated Remote Console implementation

The first diagnostic-only Remote Console is implemented for Pico 2 W
with a separate /RCON.CRT trust anchor, private-LAN TLS identity
verification, a masked local pairing token, bounded authenticated POST
exchanges, strict sequence/response framing, local cancellation and
allowlisted numeric reports. Host uses locally authenticated operator
terminal, random short-lived tokens and one bounded session; no listening
socket on device, general shell, file operation or autoconnect.

Portable tests: 14,547 host sanitizer checks, six dedicated host
session/TLS tests, full quality suite, formatting/registry and targeted
clang-tidy passed. The existing local LLVM wrapper used only the prior
Forth warning suppression; CI settings remain unchanged. Exact firmware
builds and real-device authentication/rejection tests remain gates.
See [Remote Console usage and qualification](SATCHEL7-REMOTE-CONSOLE.md).

Power Manager automated hardware qualification passed on the CI-green
`12cfa26` candidate, including controller-reported Burrows and Task
Manager dim/wake, fixed clock, scheduler, disabled dimming and restored
settings. Physical display/keyboard observation remains a separate
gate. See [hardware qualification](qualification/7.0-ALPHA-HARDWARE.md).
The next Remote Console CI build uses the measured passing 7.0 Pico 2 W
size reference; the normal percentage tolerances and hard memory limits
remain enforced.

Remote Console candidate `33dd7cc` passed all five GitHub CI jobs,
including the revised size reference. The exact verified firmware is
now installed on PicoCalc; basic health and plaintext/disconnected
launch refusals passed. Authenticated LAN exchange and rejection
qualification remain separate gates.


Remote Console physical TLS authentication and all refusal scenarios
passed on `33dd7cc`, with temporary CA cleanup verified. The final
portable suite passed 14,547 checks with zero failures. Shared HTTPS
and Gopher, scheduler and Power Manager regression passed on the exact
same build. See [Beta preparation](release-7.0/BETA-QUALIFICATION.md)
for the remaining acceptance status; no new feature development.
