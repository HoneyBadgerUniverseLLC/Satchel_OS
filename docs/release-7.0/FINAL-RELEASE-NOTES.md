# Satchel/OS 7.0.0

Satchel/OS 7.0 is the final planned major release. Feature development
is complete; maintenance focuses on bugs and reliability.

## What's new since 6.0

- HB Workbench: browse projects, edit, run and single-step supported programs.
- Burrows Commander II and HB Link: verified transfers, larger inventories,
  missing-file synchronization with conflict protection.
- Satchel Navigator: bounded HTTPS, Gopher and Gemini text with keyboard
  link navigation on Pico 2 W.
- Satchel Depot: package install/update/remove with digest and ABI checks,
  approved HTTPS catalog delivery, and LAN-only retro-service prototypes.
- Task Scheduler and Burrows: cooperative, RAM-only reminders and read-only
  file hashes, task controls and cancellation.
- Power Manager: session display policies, battery and clock diagnostics.
- Authenticated Remote Console: locally approved TLS diagnostic requests,
  short-lived pairing and no arbitrary remote shell.

## Installation

Back up your SD card and existing firmware. Choose the matching Pico,
Pico 2 or Pico 2 W UF2; verify SHA256SUMS before flashing with BOOTSEL.
The optional media-free SD starter pack should be copied without overwriting
personal files. The firmware reports 7.0.0.
See the [installation guide](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/blob/v7.0.0/docs/INSTALL.md).

## Testing and limitations

All five CI build/quality/static-analysis jobs passed on the exact
firmware source, and the local regression ran 14,547 checks with zero
failures. The exact Pico 2 W UF2 passed physical Alpha qualification,
authenticated TLS positive/negative cases, full SD readability (253 files,
13,357,652 bytes), and a final physical cold boot. The owner confirmed
physical LCD dim/wake and keyboard. Fresh Beta CI passed all five jobs;
three repeated hardware rounds, a second full SD read scan and 20,000
malformed-input sanitizer cases passed. Pico and Pico 2 are build/size-tested,
not physically tested for 7.0.0.

Networking requires Pico 2 W. The approved Depot catalog is empty at
final qualification; its human-facing Telnet, Gopher and FTPS entry services are
private LAN prototypes, not a public storefront. HTTPS is the package
delivery transport. BITE applications are trusted native code, not sandboxed.
Scheduling is cooperative and RAM-only; power profiles do not change CPU
voltage or radio/SD power. Remote Console is constrained to read-only
diagnostics with local approval and a dedicated CA.

See the [qualification report](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/blob/v7.0.0/docs/release-7.0/FINAL-QUALIFICATION.md)
and [build-source notes](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/blob/v7.0.0/docs/release-7.0/FINAL-BUILD-SOURCE.md).
Matching project and toolchain sources and SHA256SUMS accompany the firmware.
No separate prebuilt BITE add-on is shipped for 7.0.0. Please report
reproducible bugs on GitHub with your board and relevant diagnostics.

Because it works… 'nuff said.
