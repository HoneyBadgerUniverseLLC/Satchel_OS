# Satchel/OS 7.0.1 Quick Start

This page gets a ClockworkPi PicoCalc running the current Satchel/OS golden release. Use the [7.0 Handbook](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/HANDBOOK.md) and [7.0 installation guide](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/INSTALL.md) for the complete current instructions.

## Choose the firmware

Download the exact image for the board installed in your PicoCalc from the [Satchel/OS 7.0.1 release](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/releases/tag/v7.0.1):

| Board | MCU | Image |
|---|---|---|
| Raspberry Pi Pico | RP2040 | `SatchelOS_v7.0.1_pico.uf2` (see release assets) |
| Raspberry Pi Pico 2 | RP2350 | `SatchelOS_v7.0.1_pico2.uf2` (see release assets) |
| Raspberry Pi Pico 2 W | RP2350 + Wi-Fi | `SatchelOS_v7.0.1_pico2w.uf2` (see release assets) |

Verify the image against the release `SHA256SUMS` before flashing. The Pico 2 W golden image has physical qualification evidence; Pico and Pico 2 are build/size qualified only. See the release qualification record for details.

## Flash the firmware

1. Disconnect the PicoCalc from USB.
2. Hold **BOOTSEL** while reconnecting the USB cable.
3. Release BOOTSEL when the USB mass-storage drive appears.
4. Copy the matching UF2 image to that drive.
5. Wait for the board to reboot.

Use a data-capable USB cable. Never flash an image built for a different board. Firmware updates do not intentionally erase the microSD card; back up important files before updating.

## Start using Satchel

At the shell prompt, try `help`, `dashboard`, `mount`, `ls` and `home`. Insert a FAT16- or FAT32-formatted microSD card before using storage-backed features.

For SDK application development, use the [Satchel 7 SDK guide](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/tools/sdk/README.md). SDK ABI v3 and BITE format v2 are not operating-system version numbers.
