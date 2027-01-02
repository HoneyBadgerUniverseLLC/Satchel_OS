<!-- SPDX-License-Identifier: MIT
     SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC -->
# Satchel/OS 7 application SDK

**Current target:** Satchel/OS 7.0.x (golden release 7.0.1), public application ABI **v3**, BITE package format **v2**. The ABI version and package-format version are independent of the operating-system release number. The SDK is not an SDK for Satchel/OS 5.

This SDK is maintained with the Satchel for PicoCalc project. Use the `develop/satchel-7.0` maintenance branch for the current 7.0 firmware/ABI contract; the repository default branch retains historical firmware source.

The first-party SDK files identified by MIT SPDX headers, including the public ABI header at `picocalc/src/mapp.h`, are offered under the MIT terms in `tools/sdk/LICENSE`. Satchel/OS firmware and its loader implementation remain GPL-3.0-only. Third-party code retains its original license; the SDK license does not grant rights to third-party material or imply that every application is independent of the GPL.

Build the included sample in seconds with an ARM GNU toolchain and Python 3. On macOS, install the ARM GNU embedded toolchain (for example, `brew install --cask gcc-arm-embedded`) and Python 3. On Debian/Ubuntu, install `gcc-arm-none-eabi`, `libnewlib-arm-none-eabi`, `make` and `python3`.

```sh
make -C tools/sdk
```

`make` builds every sample (`hello`, `plasma`, and the three ABI probes);
`make APP=plasma` builds just one. Any `.bite` can be copied to `/apps/` on
the FAT32 microSD card and appears in the launcher. Build your own standalone
C app by placing `name.c` here and running `make APP=name`. For an application source file elsewhere in the repository, use `APP_SRC=/absolute/path/to/app.c`, `APP_NAME="Display Name"` and `BUILD_DIR=/absolute/path/to/output`. The SDK Makefile accepts additional compiler options through `APP_CFLAGS` (for example, `APP_CFLAGS=-fno-jump-tables` for code that needs to avoid Thumb jump tables).

Include `mapp.h`, define `mapp_main(const mapp_api_t *, int32_t, char **)`, and
use only the API table for firmware services. The target is freestanding and
has no libc; compile for Cortex-M0+ Thumb. The packer applies the ELF
`R_ARM_ABS32` relocations and rejects unsupported allocated sections, so code,
read-only data, initialized data, and BSS can be moved together into the
firmware's 16 KiB SRAM arena. Do not retain pointers after returning.

The packer now emits the 128-byte **format v2** header: it declares the
required ABI version, firmware version range, target architecture, required
capabilities, arena bounds, and reserved words, all documented in
[`docs/ABI.md`](../../docs/ABI.md). Format v1 headers (60 bytes) are still
loaded. `mpkg` validates a staged BITE header against the running loader
before replacing an installed package, so an incompatible build is reported
with ABI/firmware/architecture/memory guidance instead of being installed;
native installs also require explicit confirmation (`--trust` for scripts).
The package digest verifies the file matches the index; it does not
authenticate the publisher.

The ABI is append-only. The current header defines ABI v3; BITE format v2 is a separate file-container revision. Accept a loader at or above your build's minimum and test for the calls you use:

```c
if (!api || api->version < MAPP_API_VERSION_MIN) return -1;
if (api->size < sizeof(mapp_api_t)) return -1;
if (!api->capabilities || !(api->capabilities() & MAPP_CAP_GFX)) return -1;
```

**v1** exposes display control/output, blocking and nonblocking keyboard input,
line input, FAT-backed file read/write/create/delete operations, millisecond
timers, and network availability/DNS/HTTP GET where the board supports Wi-Fi.

**v2** adds capabilities, `yield()`, an indexed-colour graphics surface API
(`gfx_create`/`destroy`, `pixel`/`hline`/`vline`/`rect`/`fill_rect`/`char`,
`blit` with a transparent index, `palette`, `invalidate`, `present`), and
non-blocking `audio_tone`/`audio_stop`.

**ABI v3** adds a 4-voice mixer: `audio_note(wave, freq, duration_ms, volume,
attack_ms, release_ms, voice)` with `MAPP_WAVE_SQUARE/TRIANGLE/NOISE` and
`audio_voice_stop(voice)`. Test `MAPP_CAP_AUDIO_MIXER` before using it.

`plasma.c` plays a triangle arpeggio through the mixer and falls back to
beeps on v2 loaders. `gfxbench` on the device reports the real panel
throughput.

## ABI qualification apps

The SDK also builds the applications the ABI contract requires:

- `abi_layout_probe` — prints `mapp_api_t` and header sizes plus the pinned
  offsets; the build fails if a compile-time layout assertion moves.
- `abi_cap_probe` — prints the `MAPP_CAP_*` bits the loader reports.
- `abi_import_probe` — calls every import slot safely, skips optional calls
  when their capability is clear, and checks error paths.

## Graphics surfaces

Surfaces are 8-bit indexed, one palette per app (256 entries, xterm-style
default). Presenting only sends the dirty rectangle, because a full 320x320
frame is ~307 KiB of SPI traffic:

| Surface | Bytes | Fits |
| --- | ---: | --- |
| 320 x 320 | 102,400 | RP2350 only |
| 160 x 160 | 25,600 | both boards |
| 80 x 80 | 6,400 | both boards |

`gfx_present(surface, x, y)` copies the changed region to the panel and resets
the dirty box; `gfx_invalidate(surface)` forces a full resend, which is what a
palette-only animation needs. Surfaces are freed automatically when
`mapp_main` returns.

To package a bytecode instruction stream, use
`python3 tools/sdk/mapp_pack.py --bytecode --name "Title" input.bin output.bite`.

`.bite` is an executable format, not a sandbox: native code has the same
privileges as firmware and can corrupt the device or card. Only run apps from
sources you trust. Apps must return from `mapp_main`; there is no process
isolation or forced-stop mechanism.

## Bytecode

The loader also accepts kind `2` images (no relocations or BSS). Bytecode is a
stream starting at `entry_offset`; operands are little-endian:

| Opcode | Encoding | Operation |
|---|---|---|
| `00` | — | Halt |
| `01` | `length:u8`, bytes | Print bytes |
| `02` | `character:u8` | Print one character |
| `03` | — | Read key and push its value |
| `04` | — | Push milliseconds since boot |
| `05` | — | Pop and sleep that many milliseconds |
| `06` | `value:i32` | Push signed integer |
| `07` / `08` / `09` | — | Pop two values and push add/subtract/multiply |
| `0a` | — | Pop and print signed integer |
| `0b` | `offset:i16` | Relative jump from the next instruction |
| `0c` | `offset:i16` | Pop; jump if zero |
| `0d` | — | Clear display |
| `0e` / `0f` | — | Duplicate top / drop top |

The bytecode stack has 32 signed 32-bit slots. A malformed instruction or
stack underflow stops the module and reports it through the launcher.

## Script apps

Files in `/apps/` with `.bas`, `.c`, or `.fth` extensions are listed alongside
`.bite` programs. `.bas` uses Satchel/OS BASIC, `.c` uses the built-in Tiny C
subset (not a general C compiler), and `.fth` uses the built-in Forth subset.
An optional first-line/early comment sets a menu title:

```text
REM @app-name: My BASIC app
// @app-name: My Tiny C app
\ @app-name: My Forth app
```

BITE (Badger Instruction Transfer Executable) is the preferred suffix. The binary magic remains MAPP. Use `make APP=hello mapp` for a legacy filename.

## Version and compatibility summary

| Item | Current value | Meaning |
|---|---:|---|
| Satchel/OS | 7.0.1 | Current golden firmware release |
| Application ABI | 3 | Runtime API table version (`MAPP_API_VERSION`) |
| BITE container | 2 | 128-byte package header (`MAPP_FORMAT_VERSION`) |
| Minimum application arena | 16 KiB | Native BITE image plus BSS budget |
| Target | Cortex-M0+ Thumb | PicoCalc RP2040/RP2350 class hardware |

Do not confuse the historical root `VERSION` value on the repository default branch with the 7.0 maintenance branch. The default branch intentionally retains older firmware source; the release tag and `develop/satchel-7.0` branch carry the 7.0 product.
