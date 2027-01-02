![Satchel/OS](hb-classic-banner.svg)

# Satchel for PicoCalc

**Satchel/OS 7.0.1 is the current golden release.** This repository is the home for everything Satchel: operating system, firmware, SDK, BITE applications, Satchel Depot, desktop Satchel Store, developer tools, documentation and qualification records.

<!-- hbu-portfolio-badges -->
[![Quality](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/quality.yml/badge.svg?branch=develop%2Fsatchel-7.0)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/quality.yml) [![Build](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/build.yml/badge.svg?branch=develop%2Fsatchel-7.0)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/actions/workflows/build.yml) [![Release](https://img.shields.io/github/v/release/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases) [![License](https://img.shields.io/github/license/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc)](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/LICENSE)
<!-- /hbu-portfolio-badges -->

**Current golden release: 7.0.1 (January 1, 2027).** The root `VERSION` on historical `main` still reads 5.0.0 for legacy release compatibility; it is not the current product version. See [version source of truth](VERSION-README.md). Satchel/OS 7.0 is the final planned major release; future work is maintenance and bug fixes. An independent open-source project from Honey Badger Universe LLC, not affiliated with ClockworkPi or Raspberry Pi.

Satchel/OS turns the Clockwork PicoCalc into a small, self-contained computer for writing, programming, organizing files and getting things done. It boots into RASH (Ratel Shell); type `startx` for the keyboard-operated Burrows Micro desktop.

**[Download Satchel/OS 7.0.1](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v7.0.1)** · [User guide](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/USER_GUIDE.md) · [Installation](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/INSTALL.md) · [Command reference](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/COMMANDS.md) · [Project Wiki](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/wiki)

[Golden release record](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/release-7.0/7.0.1-GOLDEN.md) · [7.0.1 release notes](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.1/docs/release-7.0/7.0.1-RELEASE-NOTES.md) · [Qualification](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.1/docs/release-7.0/7.0.1-QUALIFICATION.md) · [Build source](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.1/docs/release-7.0/7.0.1-BUILD-SOURCE.md) · [Previous golden 7.0.0](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v7.0.0)

## The Satchel ecosystem

Satchel is a complete, local-first PicoCalc platform. Alongside the operating system, this repository is the home for the application ABI and SDK, BITE packaging tools, curated Satchel Depot, desktop Store, first-party applications, third-party developer guidance and qualification evidence.

See the [Satchel Ecosystem 1.0 integration plan](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/integration/satchel-ecosystem-1.0/docs/SATCHEL-ECOSYSTEM-1.0.md) for the architecture, developer workflow, Store requirements and application-library roadmap. The planned library spans productivity, documents, calculators, education, programming, science, engineering, creativity, media, utilities, puzzles, arcade and strategy games.

## Developer resources

- [Satchel 7 application SDK](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/tools/sdk/README.md) — targets OS 7.0.x, ABI v3 and BITE format v2.
- [Public Satchel Store](https://honeybadgeruniverse.com/Satchel-for-PicoCalc/) and [community app submission guide](https://honeybadgeruniverse.com/Satchel-for-PicoCalc/submit.html).
- [Satchel ecosystem integration plan](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/integration/satchel-ecosystem-1.0/docs/SATCHEL-ECOSYSTEM-1.0.md).

## Start here

[**Satchel/OS 7 Handbook**](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/HANDBOOK.md) is the current user and technical documentation, including the correct firmware download links, practical 7.0 workflows, command reference and recovery guide. The original 7.0.0 release records remain pinned to v7.0.0.

[Offline documentation ZIP](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/download/v7.0.1/Satchel-OS-7.0.1-Documentation.zip) · [SHA-256 checksum](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/download/v7.0.1/Satchel-OS-7.0.1-Documentation.zip.sha256).

## What's included

- **Programming** — BASIC, Tiny C, Forth and HB PILOT; HB Workbench for project browsing, editing, running and single-step debugging; native BITE applications and SDK.
- **Files** — Burrows Commander II, multi-file and recursive operations, streaming ZIP, verified trash/restore and snapshots, HB Link verified transfers and conflict-protected synchronization.
- **Productivity** — HB Editor, GraphLab, Workshop Desk, Personal Records, organizer and GPIO input logger.
- **Desktop and shell** — command history and completion, graphical launcher, task manager and cooperative, RAM-only reminders and read-only file hashes.
- **Networking (Pico 2 W)** — Wi-Fi, network time, Navigator (bounded HTTPS, Gopher and Gemini text), feed reader, HB Link and locally approved TLS Remote Console diagnostics.
- **Power and diagnostics** — session display policies, battery/clock and system health reports.
- **Media and games** — TesseraGrid, other games, MP3 and silent SMJ video on RP2350 boards.

## Satchel Depot

Depot is the curated BITE application repository. The on-device browser verifies package digests and compatibility before installation; upgrades and removal are explicit. The human-facing entry points are Telnet, Gopher and authenticated FTPS submission. Verified HTTPS is the on-device delivery mechanism, not a web storefront.

The retro services are currently LAN-only; no public endpoint is advertised. See the [Depot policy and current connection/setup details](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/SATCHEL-DEPOT.md). Native applications are not sandboxed: use software you trust.

## Getting started

1. Follow the [Quick Start](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/INSTRUCTIONS.md). Back up your files and choose the UF2 for your board: `_pico.uf2`, `_pico2.uf2` or `_pico2w.uf2`.
2. Verify the published SHA256SUMS, hold BOOTSEL while connecting USB and copy the matching image.
3. Use a FAT16 or FAT32 SD card for persistent data. The optional [7.0 SD starter pack](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/download/v7.0.1/Satchel-OS-7.0.1-SD.zip) can be copied without overwriting personal files. The pack includes current documentation and historical records.
4. Try `help`, `dashboard`, `edit -f /NOTES.TXT` or `startx`. First-time Pico 2 W owners may require [Wi-Fi provisioning](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/WIFI.md).

The exact 7.0.1 Pico 2 W image passed native and emulator regression, physical SD mount, file write/readback, software-reboot persistence and a full-file scan. Pico and Pico 2 passed build and size checks only. See the [qualification record](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.1/docs/release-7.0/7.0.1-QUALIFICATION.md) for the exact scope and limitations.

## Source and maintenance

The [v7.0.1 tag](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/tree/v7.0.1) is the matching golden source; firmware downloads and corresponding source/toolchain archives are on the [release page](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v7.0.1). The original v7.0.0 and all earlier golden releases remain intact. The [7.0 branch](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/tree/develop/satchel-7.0) is the maintenance line for this release. Earlier versions are retained. This landing page describes the released 7.0 product; the historical firmware source on main is not 7.0. Use the tag for the exact released source or the 7.0 maintenance branch for current fixes and manuals.

For development and contributor guidance see the [technical reference](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/TECHNICAL_REFERENCE.md) and [contributor guide](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/CONTRIBUTING.md).

Original Satchel/OS code is [GPL-3.0-only](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/LICENSE). Earlier MIT grants and third-party terms remain in effect; see the [license notices](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/v7.0.0/licenses/README.md). Listed under its former name Pico/OS in [Awesome PicoCalc](https://github.com/jblanked/awesome-pico-calc#community-projects).

## Community

Join the [Honey Badger Universe Discord](https://discord.gg/Vu2sq8WYbN) for informal discussion. GitHub issues are for reproducible bug reports, not Depot submissions.

*Because it works… 'nuff said.*
