# Quick Start — Satchel/OS 7.0.0

New to PicoCalc? This is the supported 7.0 installation path. You do not need
a compiler. Read the [handbook](HANDBOOK.md) and [installation guide](INSTALL.md)
for more detail.

## 1. Identify your board and download

The board inside the PicoCalc determines which UF2 you need.

| Board | Released firmware | Wi-Fi |
| --- | --- | --- |
| Pico (RP2040) | [SatchelOS_v7.0.0_pico.uf2](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.0/SatchelOS_v7.0.0_pico.uf2) | No |
| Pico 2 (RP2350) | [SatchelOS_v7.0.0_pico2.uf2](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.0/SatchelOS_v7.0.0_pico2.uf2) | No |
| Pico 2 W (RP2350) | [SatchelOS_v7.0.0_pico2w.uf2](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.0/SatchelOS_v7.0.0_pico2w.uf2) | Yes |

Do not use the original Pico W. Pico 2 W passed physical qualification; Pico
and Pico 2 passed build, size and UF2 checks, not equivalent physical tests.
Download [SHA256SUMS](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.0/SHA256SUMS)
and compare the matching file hash before flashing. On macOS run
`shasum -a 256 FILENAME.uf2`, on Linux `sha256sum FILENAME.uf2`, or on
Windows PowerShell `Get-FileHash -Algorithm SHA256 FILENAME.uf2`.

## 2. Back up and flash

1. Save work, back up the SD card off-device, and retain a known-good matching UF2.
2. Disconnect USB; hold the Pico board's BOOTSEL button while connecting its data USB port.
3. Release BOOTSEL when its removable drive appears.
4. Copy only the matching checked UF2 to the drive, wait for the automatic reboot.
5. Do not erase the entire flash. First-time Pico 2 W owners may need the
   separate upstream CYW43 firmware partition; see [Wi-Fi provisioning](WIFI.md).

## 3. Prepare storage and verify

Use a single FAT16/FAT32 SD filesystem. Formatting erases files; exFAT is not
supported. If using the [optional SD starter pack](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/download/v7.0.0/Satchel-OS-7.0.0-SD.zip),
extract it separately and copy only desired files without overwriting personal
data. The original 7.0 pack contains older manuals; prefer this current handbook.

Power off before inserting or removing the card, or unmount first and wait
for writes to finish. At the shell:

```text
version
sysinfo
kbdtest
mount
ls
dashboard
startx
```

Version should report 7.0.0. If storage is unavailable run `sdcheck` (read-only)
and see [troubleshooting](TROUBLESHOOTING.md). Use Esc to leave Burrows.
No card is required by design for the shell; cardless boot was not separately
qualified on the exact release image.

## 4. Start working

Try [the User Guide](USER_GUIDE.md), [7.0 workflows](WORKFLOWS.md) and the
[Quick Reference](QUICK_REFERENCE.md). See [INSTALL.md](INSTALL.md) for
build instructions, rather than rebuilding just to install the release.
