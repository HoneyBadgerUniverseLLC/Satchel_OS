# Satchel/OS 7 Handbook

**Version 7.0.1 • Clockwork PicoCalc • Current golden release January 1, 2027**

[Golden release record and checksums](release-7.0/7.0.1-GOLDEN.md).

Satchel/OS is a small, complete working environment for the PicoCalc: RASH,
the Burrows Micro desktop, local files and applications, programming,
personal organization and optional connectivity. This handbook is the
maintained documentation for the final major release. The original v7.0.0 firmware,
source tag and qualification evidence remain unchanged.

## Start here

| If you want to… | Read |
| --- | --- |
| Install or update firmware | [Quick Start](INSTRUCTIONS.md), [Installation and development setup](INSTALL.md) |
| Learn the device in an afternoon | [User Guide](USER_GUIDE.md), [Tutorial](TUTORIAL.md) |
| Find a command or app | [Quick Reference](QUICK_REFERENCE.md), [Command Reference](COMMANDS.md), [User Reference](USER_REFERENCE.md) |
| Build and debug a small program | [Programming on the PicoCalc](PROGRAMMING.md), [Firmware developer guide](PROGRAMMING_GUIDE.md) |
| Use the new 7.0 capabilities | [7.0 practical workflows](WORKFLOWS.md) |
| Connect, transfer and synchronize | [HB Link](HB-LINK.md), [Wi-Fi provisioning](WIFI.md), [Remote Console](SATCHEL7-REMOTE-CONSOLE.md) |
| Install or submit a BITE application | [Satchel Depot](SATCHEL-DEPOT.md) |
| Diagnose a problem or recover data | [Troubleshooting and recovery](TROUBLESHOOTING.md), [Hardware reference](HARDWARE.md) |
| Understand or maintain the firmware | [Technical Reference](TECHNICAL_REFERENCE.md), [Architecture](ARCHITECTURE.md), [ABI](ABI.md) |
| Check what was released and tested | [Release history and evidence](RELEASE-HISTORY.md) |

## Choose the correct board

| Raspberry Pi board inside PicoCalc | Firmware | Wi-Fi | 7.0 qualification |
| --- | --- | --- | --- |
| Pico (RP2040) | `SatchelOS_v7.0.1_pico.uf2` | No | Build, size and UF2 checks |
| Pico 2 (RP2350) | `SatchelOS_v7.0.1_pico2.uf2` | No | Build, size and UF2 checks |
| Pico 2 W (RP2350 + CYW43) | `SatchelOS_v7.0.1_pico2w.uf2` | Yes | Physical PicoCalc qualification plus build checks |

Pico W is not a supported release target. RP2350 includes MP3 and silent SMJ
video playback; Wi-Fi, the Navigator, online Depot, wireless HB Link and
authenticated Remote Console require Pico 2 W. Native BITE code is trusted,
not sandboxed. Files and preferences live on a FAT16/FAT32 SD card; save
and back up before formatting, flashing or replacing the card.

## Your first session

From RASH type `version`, `help`, `mount`, `ls`, `dashboard` or `startx`.
Use `palette` to search commands and `guide` for the small built-in offline
help collection. The handbook provides the fuller reference. A data-capable
USB cable also provides a serial console.

## Downloads and maintenance

[Offline documentation ZIP](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.1/Satchel-OS-7.0.1-Documentation.zip) · [SHA-256 checksum](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.1/Satchel-OS-7.0.1-Documentation.zip.sha256)

- [Pocket quick card](QUICK-CARD.TXT) — short plain-text reference for the device. Read the longer Markdown manuals on a computer; the built-in reader is intentionally limited.

- [Official 7.0.1 release](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v7.0.1) — three matching UF2s, SHA256SUMS, SD starter pack and corresponding source archives.
- [7.0 maintenance branch](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/tree/develop/satchel-7.0) — current manuals and bug fixes only.
- [Original final qualification](release-7.0/FINAL-QUALIFICATION.md) — immutable release-time scope and results.
- [Security policy](../SECURITY.md) — trusted code and transport boundaries.

The standalone documentation supplement is for the existing 7.0 firmware;
copy it to a separate directory or read it on a computer. It is not a firmware
update, app catalog, or a replacement for the original signed-off release
files. Historic qualification and roadmaps are retained as records, not
current installation instructions.

Honey Badger Universe LLC. Because it works… 'nuff said.
