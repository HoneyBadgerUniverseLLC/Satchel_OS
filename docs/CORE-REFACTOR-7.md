# Satchel/OS 7 core refactoring

The 7.0 development line is the sole target of this architecture work.
Baseline: e9d5dc67ddebe460415e826b5ab29ccc058cdc39 (develop/satchel-7.0).
6.0 and earlier releases remain maintenance-only.

## Design

- Keep the single-image, bare-metal C11 model; no unnecessary runtime,
  dynamic allocation, threading or abstraction.
- Separate hardware startup, shell state, command parsing/dispatch, storage
  persistence, app lifecycle and device services through explicit interfaces.
- Give each subsystem a clear owner. Prefer caller-owned bounded state and
  independently host-testable logic.
- Preserve RASH behavior, BITE ABI, on-card formats, supported board variants
  and memory budgets. Do not turn on Core 1 as a side effect of refactoring.
- Continue extracting portable logic from main.c; then examine network
  transport versus network commands and FAT state versus storage operations.

## Qualification

1. Review each small change before integration. No automatic publication.
2. Run strict host builds, sanitizer tests, native simulator checks and
   host-tool integration suites. Record toolchain limitations separately.
3. Build UF2 images for RP2040, RP2350 and Pico 2 W; compare flash/RAM size
   against the same-source baseline. Test hardware separately before release.
4. Preserve release tags, existing firmware installations and user data.

## First increment

The shell variable table moves from main.c into core/shell_vars.c, retaining
16 entries and the previous bounded string sizes. RASH still owns persistence
and presentation. The API takes an explicit table pointer, allowing isolated
test instances. Alias expansion is the next incremental extraction.
