# Satchel/OS 5.0.0 — December 24, 2026

The next major Satchel/OS release brings native Internet Radio, improved MP3 playback and live volume adjustment, expanded themes, setup and local time-zone improvements, faster SD integrity scans and six standalone BITE utilities.

## Downloads and installation

Select the exact Pico, Pico 2 or Pico 2 W UF2. Back up your SD card, copy the contents of the SD ZIP to a FAT16/FAT32 card, then flash the correct UF2 in BOOTSEL mode. See [Wi-Fi provisioning](WIFI.md) for a fresh Pico 2 W: Wi-Fi and Radio are enabled, with the separate upstream vendor firmware installed using the SDK helper. Existing provisioning is preserved during normal updates.

## Qualification

- All three firmware builds and size gates passed; 13,835 automated checks, zero failures.
- Physical Pico 2 W readback, Wi-Fi reconnect, NTP, keyboard, 158-file SD read scan (72.3 s), cancellation, checksum-verified backup/recovery and 15 application launch/exit checks passed.
- Offline MP3 transport and zero missing samples passed. Internet Radio sounded continuous and clear in physical listening; 28 missing samples over 60 seconds steady and 242 over 45 seconds with volume changes were accepted as insignificant. Zero radio-underrun criterion was not met.
- Pico and Pico 2 were build-qualified, not physically tested. Exact physical checks used the Pico 2 W; serial launch checks are not independent visual confirmation of every screen.

The release contains the exact tested main firmware binaries, clean SD distribution and matching firmware build source. Source uses pinned SDK 055ec2725b7ccdd0c648294d9abe7e48b17fafdc and driver bed438f119cfba03f75957fceb6a5623ef95e6d9, GNU Arm 14.3.1; external dependencies are available from their original upstream locations via the Makefile. Vendor images are separate; no combined private QA image is distributed.
