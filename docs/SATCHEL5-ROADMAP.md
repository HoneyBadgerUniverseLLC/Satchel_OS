# Satchel/OS 5 development roadmap


> **Historical roadmap:** This document records Satchel/OS 5 planning. The current golden release is 7.0.1; current work follows `AGENTS.md` and the ecosystem integration plan.

Satchel is a self-contained PicoCalc workstation, not a second PicoWare.
Keep RASH, Burrows Micro, BITE and legacy MAPP compatibility, BASIC, Tiny C,
Forth, HB PILOT, existing documents, and the cooperative runtime. Preserve
the Pico/Pico 2/Pico 2 W targets; explicitly gate capabilities on hardware.

PicoWare's public documentation (jblanked/Picoware, GPL-3.0) identifies useful
ideas: an interactive host simulator, USB screen streaming, community app
distribution, image/audio viewing and integrated editing. Satchel already has
foundations for most. Implement original, architecture-appropriate extensions;
do not copy source, artwork, games or interface. No release commitment is
made by this roadmap.

| Phase | Existing foundation | Intended improvement | Acceptance |
| --- | --- | --- | --- |
| 1 | tools/sim/runtime.c and SDK | Scripted keyboard input, then optional interactive host viewer and original controls | Deterministic app cases, legacy gallery screenshot compatibility, safe fixture roots, macOS/Linux tests |
| 2 | tools/hb-link, docs/HB-LINK.md | Explicit USB snapshots; investigate bounded frame deltas and local desktop companion | Versioned wire framing, timeouts, corruption/disconnect/recovery, no unsolicited screen transmission; real PicoCalc serial capture |
| 3 | tools/hub, core/mpkg.c, SDK | Offline SD catalogue and trusted BITE installation; improve search, provenance, board/ABI guidance | Fixture indexes, digest/provenance verification, path safety, rollback after interruption, no auto-execution; no claim that hashes alone authenticate publishers |
| 4 | picocalc/src/media/player.c, tjpgd, browser/audio | Read-only bounded BMP then JPEG stills, WAV PCM streaming | Dimensions/stride/RIFF overflow, unsupported/truncated input, cancellation, EOF, memory and SD throughput; physical image and speaker QA |
| 5 | Screen editor, RASH, power management | Small verified workflow gaps, optional original light screensavers | Correct return to caller, no changed document loss, idle/wake behavior, latency and power tests |
| 6 | Existing firmware/ABI and QA | Release integration | Exact commit and artifact qualification; owner approval |

Defer unattended firmware flashing. A manual verified update checker may be
researched independently if recovery is proven. Skip new scripting runtimes,
social/email features, game console emulation, BLE experimentation, new
security-sensitive remote management and multicore redesign. Existing language
integration, shell autocomplete, basic graphics/audio and app packaging are
strengths rather than replacements. Assess ZIP, PSRAM, richer graphics and
other device capabilities only for specific measured needs and board fit.

## Verification discipline

For each phase, capture baseline and candidate evidence for affected host
tests, malformed and interrupted inputs, supported hardware, memory and
storage budgets, UI return paths and cancellation. No changes to BITE layout
or permissions without explicit compatibility review. Native apps are not
sandboxed; only run trusted code. Do not alter Wi-Fi credentials or real user
SD cards. Keep known-good 4.x firmware, separate scratch/test cards and
backups. RP2040 should not incur unnecessary RP2350 or networking costs.

Run the repository's existing host test, simulator/gallery, command and
documentation checks as applicable. For firmware changes build each board,
compare text/static RAM/heap/stack and latency to the known-good baseline,
and exercise RASH, Burrows Micro, editor recovery, FAT copy/trash/snapshots,
BITE loading, TesseraGrid and relevant physical devices. A host simulator
does not prove physical keyboard, LCD, SD, audio or Wi-Fi operation. Document
unavailable checks; never mark them passing.

## Five workstation features — approved December 23, 2026

- **Control Center:** open with control (prefs remains an alias); staged theme, backlight, sound and other preferences; immediate user-initiated Wi-Fi actions only on Pico 2 W.
- **SD Card Manager:** sdman offers allocation usage, cancellable read-only FAT entry/mirror checks, file browsing and explicitly confirmed on-card backup/restore. It is not a full fsck or physical media test; no automatic repair.
- **Quick Launch:** press F at the Burrows desktop, or run quick. Pin up to six built-in apps in /QUICK.TXT, with numeric accelerators and recent-app access. No implicit pin eviction. quick list / pin APP / unpin APP.
- **Offline Help:** guide opens searchable, local workflow pages with command examples and no execution or network access.
- **Diagnostics:** live metrics and local, non-overwriting DIAGnnnn.TXT exports; no credentials, device name, network identifiers or document content.

All five need exact-candidate host, target emulator and physical qualification; 5.0.0 in this development tree does not authorize release or establish readiness.
