![Satchel/OS](hb-classic-banner.svg)

# Satchel for PicoCalc

**Satchel/OS 7.0.1 is the current golden release.** This repository is the home for the complete Satchel platform: operating system, SDK, BITE applications, Satchel Depot, desktop Satchel Store, developer tools and documentation.

<!-- hbu-portfolio-badges -->
[![Quality](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/quality.yml/badge.svg?branch=develop%2Fsatchel-7.0)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/quality.yml) [![Build](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/build.yml/badge.svg?branch=develop%2Fsatchel-7.0)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/build.yml) [![Release](https://img.shields.io/github/v/release/HoneyBadgerUniverseLLC/Satchel_OS)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases) [![License](https://img.shields.io/github/license/HoneyBadgerUniverseLLC/Satchel_OS)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/LICENSE)
<!-- /hbu-portfolio-badges -->

**Current golden release: 7.0.1 (January 1, 2027).** Satchel/OS 7.0 is the final planned major release; future work is maintenance and bug fixes. An independent open-source project from Honey Badger Universe LLC, not affiliated with ClockworkPi or Raspberry Pi.

Satchel/OS turns the Clockwork PicoCalc into a small, self-contained computer for writing, programming, organizing files and getting things done. It boots into RASH (Ratel Shell); type `startx` for the keyboard-operated Burrows Micro desktop.

**[Download Satchel/OS 7.0.1](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v7.0.1)** · [User guide](docs/USER_GUIDE.md) · [Installation](docs/INSTALL.md) · [Command reference](docs/COMMANDS.md) · [Project Wiki](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/wiki)

[Original 7.0.0 release notes](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/docs/release-7.0/FINAL-RELEASE-NOTES.md) · [Qualification](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/docs/release-7.0/FINAL-QUALIFICATION.md) · [Build source](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/docs/release-7.0/FINAL-BUILD-SOURCE.md) · [Previous 6.0.0 release](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v6.0.0)

[Golden release record](docs/release-7.0/7.0.1-GOLDEN.md) · [7.0.1 maintenance notes](docs/release-7.0/7.0.1-RELEASE-NOTES.md) · [Qualification](docs/release-7.0/7.0.1-QUALIFICATION.md) · [7.0.1 build and source](docs/release-7.0/7.0.1-BUILD-SOURCE.md)

## Start here

[**Satchel/OS 7 Handbook**](docs/HANDBOOK.md) is the current user and technical documentation, including the correct firmware download links, practical 7.0 workflows, command reference and recovery guide. The original 7.0.0 release records remain pinned to v7.0.0.

[Offline documentation ZIP](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/download/v7.0.1/Satchel-OS-7.0.1-Documentation.zip) · [SHA-256 checksum](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/download/v7.0.1/Satchel-OS-7.0.1-Documentation.zip.sha256).

## What's included

- **Programming** — BASIC, Tiny C, Forth and HB PILOT; HB Workbench for project browsing, editing, running and single-step debugging; native BITE applications and SDK.
- **Files** — Burrows Commander II, multi-file and recursive operations, streaming ZIP, verified trash/restore and snapshots, HB Link verified transfers and conflict-protected synchronization.
- **Productivity** — HB Editor, GraphLab, Workshop Desk, Personal Records, organizer and GPIO input logger.
- **Desktop and shell** — command history and completion, graphical launcher, task manager and cooperative, RAM-only reminders and read-only file hashes.
- **Networking (Pico 2 W)** — Wi-Fi, network time, Navigator (bounded HTTPS, Gopher and Gemini text), feed reader, HB Link and locally approved TLS Remote Console diagnostics.
- **Power and diagnostics** — session display policies, battery/clock and system health reports.
- **Media and games** — TesseraGrid, other games, MP3 and silent SMJ video on RP2350 boards.

## The complete Satchel platform

See the [Satchel Ecosystem 1.0 plan](docs/SATCHEL-ECOSYSTEM-1.0.md) for the architecture, SDK and Store requirements, application-library roadmap, contribution rules and qualification gates. The goal is a broad collection of useful and entertaining PicoCalc applications across productivity, education, programming, science, engineering, creativity, documents, utilities, puzzles, arcade and strategy games.

The new native macOS [Satchel Store preview](store/macos/SatchelStore/README.md) browses the approved Depot catalog, verifies downloads and provides an SDK build panel. Open `store/macos/SatchelStore/Package.swift` in Xcode to work on it.

## Satchel Depot

Depot is the curated BITE application repository. The on-device browser verifies package digests and compatibility before installation; upgrades and removal are explicit. The human-facing entry points are Telnet, Gopher and authenticated FTPS submission. Verified HTTPS is the on-device delivery mechanism, not a web storefront.

The retro services are currently LAN-only; no public endpoint is advertised. See the [Depot policy and current connection/setup details](docs/SATCHEL-DEPOT.md). Native applications are not sandboxed: use software you trust.

## Getting started

1. Follow the [Quick Start](docs/INSTRUCTIONS.md). Back up your files and choose the UF2 for your board: `_pico.uf2`, `_pico2.uf2` or `_pico2w.uf2`.
2. Verify the published SHA256SUMS, hold BOOTSEL while connecting USB and copy the matching image.
3. Use a FAT16 or FAT32 SD card for persistent data. The optional [7.0 SD starter pack](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/download/v7.0.1/Satchel-OS-7.0.1-SD.zip) can be copied without overwriting personal files. The pack includes the current handbook and historical records.
4. Try `help`, `dashboard`, `edit -f /NOTES.TXT` or `startx`. First-time Pico 2 W owners may require [Wi-Fi provisioning](docs/WIFI.md).

The exact 7.0.1 Pico 2 W image passed native and emulator regression, physical SD mount, file write/readback, reboot persistence and a full-file scan. Pico and Pico 2 passed build and size checks only. The original v7.0.0 CI passed all five firmware/quality jobs. The 7.0.1 rebuild has separate qualification evidence. See the [qualification record](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/docs/release-7.0/FINAL-QUALIFICATION.md) for the scope and limitations.

## Source and maintenance

The original [v7.0.0 tag](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/tree/v7.0.0) is preserved as the matching original release source. The 7.0.1 firmware, source, and corresponding-source archives are maintained separately at the [7.0.1 release page](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v7.0.1). The [7.0 branch](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/tree/develop/satchel-7.0) is the maintenance line for this release. Earlier versions are retained. The main landing page links here; the published v7.0.0 tag remains the exact original release source.

For development and contributor guidance see the [technical reference](docs/TECHNICAL_REFERENCE.md) and [contributor guide](docs/CONTRIBUTING.md).

Original Satchel/OS code is [GPL-3.0-only](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/LICENSE). Earlier MIT grants and third-party terms remain in effect; see the [license notices](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/licenses/README.md). Listed under its former name Pico/OS in [Awesome PicoCalc](https://github.com/jblanked/awesome-pico-calc#community-projects).

## Community

Join the [Honey Badger Universe Discord](https://discord.gg/Vu2sq8WYbN) for informal discussion. GitHub issues are for reproducible bug reports, not Depot submissions.

*Because it works… 'nuff said.*
