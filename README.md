![Satchel/OS](hb-classic-banner.svg)

# Satchel/OS 7.0 — Beta

<!-- hbu-portfolio-badges -->
[![Quality](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/workflows/quality.yml/badge.svg?branch=develop%2Fsatchel-7.0)](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/workflows/quality.yml) [![Build](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/workflows/build.yml/badge.svg?branch=develop%2Fsatchel-7.0)](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/actions/workflows/build.yml) [![Release](https://img.shields.io/github/v/release/HoneyBadgerUniverseLLC/Satchel_OS?include_prereleases)](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases) [![License](https://img.shields.io/github/license/HoneyBadgerUniverseLLC/Satchel_OS)](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/blob/main/LICENSE)
<!-- /hbu-portfolio-badges -->

[Project Wiki](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/wiki)

Satchel/OS 7.0 Beta is available for testing. The stable release is 6.0.0; 6.x remains maintenance-only. This is the final planned major release. Independent of ClockworkPi and Raspberry Pi. See the [7.0 roadmap](docs/SATCHEL7-IDEAS.md).

Satchel/OS turns the Clockwork PicoCalc into a small, self-contained computer. You can write a BASIC program, edit notes, manage files and play games directly on the handheld. It boots into RASH (Ratel Shell), with output on both the LCD and the USB serial console.

[Download 7.0 Beta](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v7.0.0-beta.1) · [Download stable 6.0.0](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v6.0.0) · [Start here: User guide](docs/USER_GUIDE.md) · [Installation and development](docs/INSTALL.md) · [Programming guide](docs/PROGRAMMING_GUIDE.md) · [Technical guide](docs/TECHNICAL_REFERENCE.md)

[Release notes and known limitations](docs/release-6.0/RELEASE-NOTES.md) · [Qualification results](docs/qualification/6.0-FILE-APPS-HARDWARE.md) · [Previous 5.0.0 release](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v5.0.0)

The released 6.0 Pico 2 W firmware passed physical file/ZIP, serial transfer, records, Wi-Fi and Web, LCD and keyboard checks. Pico and Pico 2 passed build, size and UF2 checks only.

## What's included

- **Programming** — BASIC, Tiny C, Forth and HB PILOT, plus support for native applications.
- **Files and editing** — A full-screen text editor, a file browser that opens documents by type, and a list of the six most recent documents.
- **Shell** — Command history, tab completion, built-in help, cooperative jobs and reminders.
- **Burrows Micro** — Keyboard-operated desktop, launcher and file browser; type `startx` to open it.
- **Storage** — Cancellable directory copies and integrity checks, verified trash/restore and document snapshots.
- **Pico 2 W networking** — Wi-Fi, network time, HB Link and a remote shell.
- **RP2350 media** — MP3 audio and silent SMJ video playback on Pico 2 and Pico 2 W.

## New in 7.0 Beta

- HB Workbench: source-focused project browser, full-screen editing, run and single-step debugging.
- Commander II and HB Link: verified missing-file transfers and explicit two-way synchronization; existing conflicting files are protected.
- Satchel Navigator: bounded HTTPS, Gopher and Gemini text browsing, with keyboard-selected links. Wi-Fi features require Pico 2 W.
- Satchel Depot: curated BITE package browser, verified install/update/remove and an approved online manifest. Human-facing entry is planned through Telnet, Gopher and FTPS; the current entry services are private LAN prototypes.
- Task Scheduler and Burrows: cooperative RAM-only reminders and read-only file hashes, with a task manager and explicit cancellation.
- Power Manager: session-only display policies and battery/clock diagnostics; no CPU voltage changes or deep sleep.
- Remote Console: locally approved, certificate-verified LAN diagnostic sessions. Read-only operations, no arbitrary remote commands.

See the [7.0 hardware qualification](docs/qualification/7.0-ALPHA-HARDWARE.md) and [Beta preparation](docs/release-7.0/BETA-QUALIFICATION.md) for tested scope and limitations. The Beta is a prerelease, not the stable 7.0 release.

## New in 6.0

- Dual-pane Burrows Commander with multi-file and recursive operations, plus streaming ZIP Desk.
- HB Editor highlighting, search and undo; GraphLab, Workshop Desk, personal records and GPIO input logger.
- Satchel Web verified HTTPS text and feed reader on Pico 2 W, and streamed HB Link serial transfers.
- Improved SD initialization and static display diagnostics.

## Getting started

New to PicoCalc? The [user guide](docs/USER_GUIDE.md) walks through installing the firmware, writing and saving a note, using the organizer, managing files, programming in BASIC and protecting your work. The [user reference](docs/USER_REFERENCE.md) covers detailed commands, apps and limitations.

Download the UF2 that matches the Raspberry Pi board inside your PicoCalc. Choose the file ending in `_pico.uf2`, `_pico2.uf2` or `_pico2w.uf2`. Hold **BOOTSEL** while connecting USB, then copy the UF2 to the drive that appears. The board reboots automatically.

Satchel/OS is designed to boot without a SD card; this was not separately qualified on the released image. Use a FAT16 or FAT32 card to save files and settings. The Beta includes an optional [SD starter pack](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.0-beta.1/Satchel-OS-7.0.0-beta.1-SD.zip).

## A first session

At the prompt, type `help` to list commands or `palette` to search by name. With a card installed, try `edit -f /NOTES.TXT`. Type a few lines, press **Ctrl+S** to save, then **Ctrl+X** to return to the shell. Use `recent` to reopen the note or `browse` to find it on the card.

Use `prefs` to change display and editor settings or enable [draft recovery](docs/CHANGELOG.md). If a session ends unexpectedly, use `resume` to review the draft before saving it.

[Command reference](docs/COMMANDS.md) · [PicoCalc boot checks](docs/qualification/3.1.0-sd-boot.md) · [Contributing](docs/CONTRIBUTING.md)

Listed under its former name, Pico/OS, in [Awesome PicoCalc](https://github.com/jblanked/awesome-pico-calc#community-projects).

Original Satchel/OS code is [GPL-3.0-only](LICENSE). Earlier MIT grants and third-party licenses remain in effect. See the [legacy license](LICENSE-MIT-LEGACY) and the separate [minimp3 CC0 notice](picocalc/src/media/LICENSE.minimp3). Firmware dependency terms remain applicable.

## Satchel/OS 6.0.0

See the [release notes](docs/release-6.0/RELEASE-NOTES.md).

Maintained by Honey Badger Universe LLC. Existing copyright, license grants and third-party notices remain in effect.

## Community

Join the [Honey Badger Universe Discord](https://discord.gg/Vu2sq8WYbN) for informal project discussion. Please use GitHub for reproducible bug reports and source changes.
