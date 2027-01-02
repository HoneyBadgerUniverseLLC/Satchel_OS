<!-- SPDX-License-Identifier: MIT
     SPDX-FileCopyrightText: 2026 Honey Badger Universe LLC -->
# Satchel/OS application SDK

The first-party SDK files identified by MIT SPDX headers, including the public ABI header at `picocalc/src/mapp.h`, are offered under the MIT terms in `tools/sdk/LICENSE`. Satchel/OS firmware and its loader implementation remain GPL-3.0-only. Third-party code retains its original license; the SDK license does not grant rights to third-party material or imply that every application is independent of the GPL.

Build the included sample in seconds with an ARM GNU toolchain and Python 3:

```sh
make -C tools/sdk
```

`make` builds every sample (`hello`, `plasma`, and the three ABI probes);
`make APP=plasma` builds just one. Any `.bite` can be copied to `/apps/` on
the FAT32 microSD card and appears in the launcher. Build your own standalone
C app by placing `name.c` here and running `make APP=name`.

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

The ABI is append-only. Accept a loader at or above your build's minimum and
test for the calls you use:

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

**v3** adds a 4-voice mixer: `audio_note(wave, freq, duration_ms, volume,
attack_ms, release_ms, voice)` with `MAPP_WAVE_SQUARE/TRIANGLE/NOISE` and
`audio_voice_stop(voice)`. Test `MAPP_CAP_AUDIO_MIXER` before using it.

`plasma.c` plays a triangle arpeggio through the mixer and falls back to
beeps on v2 loaders. `gfxbench` on the device reports the real panel
throughput.

## Satchel command-line helper

The repository-level `tools/satchel` helper provides a small developer workflow:

```sh
./tools/satchel new MyApp applications/community/MyApp
./tools/satchel build MyApp applications/community/MyApp/main.c
./tools/satchel inspect build/apps/MYAPP.bite
./tools/satchel validate build/depot-candidates/candidate-index.json
./tools/satchel test
```

`new` creates a non-overwriting starter project. `build` invokes this SDK and
prints the package metadata. `inspect` validates the BITE header, file length,
entry point and 16 KiB arena budget. `validate` verifies a candidate index and
its package bytes; it requires `not_for_device_install: true` and never
publishes or approves packages. `test` runs the host application and Hub
suites. Use `/usr/bin/clang` on macOS when the active compiler has sanitizer
runtime issues. The helper does not flash hardware or modify firmware.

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
