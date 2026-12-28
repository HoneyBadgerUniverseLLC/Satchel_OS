# Satchel/OS 7 — troubleshooting and recovery

[Handbook](HANDBOOK.md) · [Installation](INSTALL.md) · [Hardware reference](HARDWARE.md)

Start with diagnosis, not reformatting or blind firmware changes. Preserve
personal data on a separate computer before making repair attempts.
The exact Pico 2 W image was physically qualified. Pico and Pico 2 have
build/size/UF2 checks only. Avoid extrapolating tests across board types.

| Symptom | First check | Next step |
| --- | --- | --- |
| Board does not appear in BOOTSEL | Data-capable cable, direct USB port, actual board BOOTSEL | Check board connection; don't erase flash |
| Device boots unexpected version | `version`, matching UF2 filename/hash | Verify exact board; reflash only known-good matching release |
| SD unavailable | `mount`, `sdinfo`, FAT16/FAT32 | Power off or unmount before reseating; test separate known-good card |
| Files unreadable | `sdcheck`, `sdcheck full` | Stop writes; copy recoverable files off-card, use host tools only on a backup |
| Keyboard/LCD issue | `kbdtest`, `sysinfo`, USB serial console | Wake/dim check, Ctrl+L, diagnostics display, save before controlled restart |
| Wi-Fi will not connect | Pico 2 W, `wifi status`, `wifi scan` | Check [provisioning](WIFI.md), reconnect; protect passwords |
| HTTPS/Gemini fails | Clock, CA path, hostname, supported URL | Obtain a valid trust anchor, never disable verification |
| Depot empty or stale | `mpkg repo`, `depot refresh`, clock and CA | Allow index cache refresh; check policy/approved endpoint |
| Depot refuses install/update | `mpkg info NAME`, `depot verify` | Protect existing unmanaged files, modified files and staged backups |
| Commander/sync conflict | Compare preview, size and digest | Choose a separate destination; no automatic overwrite |
| Scheduled job stalls | `schedule list`, foreground app, six slots | Return to RASH/Burrows, clear finished jobs; no persistent queue |
| Remote Console fails | Private host, dedicated /RCON.CRT, clock, current one-use token | Check certificate identity, local consent, timeouts; no public listener |

## Safe health checks

```text
version
uname -a
sysinfo
kbdtest
sdinfo
sdcheck
diagnostics show
```

Run `sdcheck full` when appropriate; it reads the files and reports
errors but does not repair FAT or verify the authenticity of file contents.
`diagnostics export` writes a unique report on mounted SD; inspect
before sharing. The USB serial console can help when LCD/input is
unavailable. Do not manipulate the card during a write.

## Preserve and recover

- Save documents while the device is healthy. Copy important files off-card.
  An on-card backup is not a replacement for a separate backup.
- `backup list` and the SD Manager show local backup state. Restore adds
  missing files only; inspect the copy and never delete the source just
  because a transfer reported success.
- Use `recent list`, `snapshot list /PATH` and `resume` for document
  recovery. Restore snapshots to a **new** path. Draft recovery is
  optional and plaintext. A failed ZIP/copy operation may leave partial
  new files: inspect them before retrying.
- FAT is not journaled; do not pull the SD card during writes. Use
  `shutdown`, wait for state to flush, then physically switch off.
- Reflash only the matching checked UF2 with BOOTSEL. If rolling back,
  retain the current image and backup; verify behaviour before relying on
  older firmware. Never reformat an SD or erase full flash as a first step.

## Reporting

For reproducible faults, include board type, firmware version, command,
expected and observed result, scope (SD/USB/Wi-Fi), and relevant safe
diagnostic output. Avoid passwords, tokens, network identifiers, private
paths, personal file contents and private keys. Use the
[GitHub issue tracker](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/issues)
for ordinary firmware defects and [security policy](../SECURITY.md) for
vulnerabilities. Do not use issues as a Depot submission route.

Historic issues and physical test observations are recorded in
[Release history](RELEASE-HISTORY.md); an old result is not evidence that
a particular current fault has the same cause.
