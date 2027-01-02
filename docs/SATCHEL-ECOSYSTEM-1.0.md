# Satchel for PicoCalc — Ecosystem 1.0

Satchel for PicoCalc is the single home for the complete Satchel platform: Satchel/OS firmware and releases, application ABI and SDK, BITE packaging, Satchel Depot, desktop Satchel Store, developer tooling, first-party applications, third-party contribution guidance, qualification evidence and user/developer documentation.

The current stable foundation is Satchel/OS 7.0.1. Its firmware, tag, release assets and historical golden releases are immutable inputs to this integration. Ecosystem development happens on dedicated branches and in isolated workspaces. No application, catalog, Store or SDK work is allowed to silently alter released firmware.

## Product map

| Component | Responsibility | Source of truth |
|---|---|---|
| Satchel/OS | Handheld OS, shell, desktop, drivers and built-in tools | `picocalc/`, release records and firmware workflows |
| Application ABI | Stable, append-only native application contract | `picocalc/src/mapp.h`, `docs/ABI.md` |
| Satchel SDK | External build environment, examples, ABI probes and BITE packer | `tools/sdk/` |
| Satchel Depot | Curated, versioned application catalog and verified package delivery | `tools/hub/depot-approved.json`, `docs/SATCHEL-DEPOT.md` |
| Satchel Store | Native macOS SwiftUI desktop client for catalog browsing, verified downloads, BITE inspection and SDK builds | Implemented preview 0.1.0 at `store/macos/SatchelStore/`; Swift package, tests and local `.app` build |
| Developer tools | Build, lint, inspect, validate, package and test applications | `tools/`, `standalone-apps/`, CI workflows |
| Applications | First-party and approved third-party BITE programs | `standalone-apps/` and `tools/hub/depot-packages/` |
| Qualification | Reproducible host, emulator and physical-device evidence | `tools/quality/`, `tools/hardware/`, `docs/qualification/` |

## Repository organization target

```text
picocalc/                 firmware, loader, ABI and hardware integration
release/                  immutable release records and release automation
docs/                     user, developer, architecture and policy documentation
tools/sdk/                public application SDK and BITE packer
tools/hub/                Depot catalog, validation, delivery and retro kiosks
standalone-apps/          first-party application source and host tests
applications/             future curated application source tree, grouped by genre
store/macos/              Satchel Store Xcode project and tests (after audit/migration)
tools/quality/             host checks, package validation and licensing gates
tools/hardware/            emulator/physical qualification harnesses and fixtures
```

Do not move or rename existing source trees merely to match this sketch. Migrations must preserve history where practical, maintain current build entry points, and be separately reviewed.

## Application library: collection plan

The aim is a broad, useful and entertaining library, not a large count of unmaintained binaries. Applications should be small, keyboard-friendly, offline-first, explicit about SD/network access, and compatible with the documented ABI. Each app needs source, license/provenance, reproducible build instructions, metadata, host tests, package digest and a physical qualification record before Depot approval.

### Existing first-party collection

| Application | Genre | Current standing |
|---|---|---|
| RADIX | Calculator / number tools | Depot 1.0.0 approved; exact artifact and digest recorded |
| UNITDESK | Unit conversion | Existing standalone source; new Depot build requires review |
| DATEDESK | Date and time utility | Existing standalone source; new Depot build requires review |
| RESISTOR | Electronics reference | Existing standalone source; informational only; new Depot build requires review |
| FOCUS | Productivity / timer | Existing standalone source; new Depot build requires review |
| COURIER | Puzzle / arcade | Existing standalone source; new Depot build requires review |
| WORKSHOP | Engineering calculator | Existing prototype; 6.x provenance/qualification must be checked before packaging |
| COMMANDR | File utility | Existing read-only BITE prototype; native firmware file manager is separate |
| ZIPDESK | Archive utility | Existing read-only BITE prototype; native firmware archive tools are separate |

The table distinguishes source already present from approved downloadable packages. Never imply that an application is in Depot merely because its source exists.

### Target genres and application slate

The following is a prioritized product backlog, not a claim that these programs already exist. Names are working titles and may change after checking for collisions.

| Genre | Candidate applications | Notes |
|---|---|---|
| Productivity | NoteStack, Daybook, TaskList, Pocket Planner, QuickMemo, Stopwatch, World Clock | Offline, plain-text export, keyboard-first |
| Office and documents | TextView, Markdown Reader, CSV Desk, TablePad, Pocket Writer, Print Layout | Favor open formats; no proprietary document dependencies |
| Calculators and reference | Scientific Calc, Programmer Calc, Hex Desk, Fraction Lab, Finance Calc, DateSpan, Ohm's Law, Resistor Color, Logic Table | Explicit precision/rounding and reference limitations |
| Programming and education | BASIC Lab, C Snippets, Forth Tutor, PILOT Lessons, Algorithm Visualizer, ASCII/Unicode Chart, CodePad | Builds on existing languages and SDK; no claim of a full C compiler |
| Science and engineering | UnitDesk expansion, Geometry Lab, Physics Pocketbook, Electronics Bench, GearCalc, GraphLab companion, Coordinate Converter | Clearly label approximations and units |
| Games — puzzles | TesseraGrid variants, Sudoku, Mines, Reversi, 2048-style number puzzle, Sokoban, Mastermind, Word Search | Original code/art or verified compatible open licenses |
| Games — arcade | Courier expansions, Snake, Breakout, Space Rocks, Paddle, Lunar Lander, Maze Runner | Small controls, pause/resume, high-score persistence opt-in |
| Games — strategy | Chess clock / board, Checkers, Connect Four, Reversi, tactical grid puzzle | AI difficulty scaled to device; no network dependency |
| Graphics and creativity | Pixel Studio, Sprite Animator, Palette Lab, Pattern Maker, Tile Designer, ASCII Art | Use existing indexed-color graphics capabilities |
| Audio and media | Tone Studio, Metronome, Chiptune Sequencer, WAV/SMJ browser, Playlist | Only formats and performance actually supported by hardware |
| Files and data | File Inspector, Checksum Desk, Text Search, CSV Viewer, ZIP Inspector, Backup Planner | Preview-first; no destructive operation without confirmation |
| Networking — Pico 2 W | Feed Reader, Gopher Browser, Gemini Bookmark Manager, LAN Drop, HB Link Companion | Network features optional; clear TLS/plaintext status |
| Hardware and diagnostics | System Monitor, Battery Notebook, GPIO Lab, SD Card Check, Keyboard Tester, Display Test | Read-only by default; destructive diagnostics separately gated |
| Accessibility and learning | Typing Tutor, Keyboard Trainer, Flash Cards, Math Drills, Language Cards, Morse Practice | Large readable text and simple navigation |

### First additional candidate batch (January 2, 2027)

Three original first-party applications have been added outside the stable firmware:

- **ASCII Chart** — paged decimal/hex/character reference for developers.
- **Morse Trainer** — converts entered letters and digits to audible Morse using the optional audio capability; refuses transmission when the capability is unavailable.
- **Typing Tutor** — short keyboard practice lessons with exact-match scoring.

All three compile as BITE modules. Host behavior tests pass. Candidate packages and SHA-256 metadata are generated under the ignored `build/depot-candidates/` directory. They are explicitly not approved Depot packages; physical PicoCalc keyboard/display/audio tests remain outstanding. The approved `tools/hub/depot-approved.json` is unchanged.

### Second first-party candidate batch (January 2, 2027)

Four more native BITE candidates now build against the existing ABI:

- **Sudoku** — beginner puzzle with row/column/box conflict checking and protected clues.
- **Reversi** — two-player-versus-simple-computer strategy game with legal flip detection and pass handling.
- **NoteStack** — in-memory session notes; deliberately does not write user files in this prototype.
- **Flashcards** — computing-basics question/answer review with flip and next/previous navigation.

All four compile into the 16 KiB application arena and pass BITE header/size/digest checks. Their interactive flows still need physical PicoCalc verification and dedicated behavior tests; they are not approved Depot downloads. The reproducible candidate inventory now contains 16 packages (the nine original standalone apps plus seven first-party additions), with RADIX the only exact approved artifact.

### Second first-party candidate batch (January 2, 2027)

Four more native BITE candidates now build against the existing ABI:

- **Sudoku** — beginner puzzle with row/column/box conflict checking and protected clues.
- **Reversi** — strategy game with legal move checking and a simple computer opponent.
- **NoteStack** — in-memory session notes; deliberately does not write user files in this prototype.
- **Flashcards** — computing-basics review with flip and next/previous navigation.

All four compile into the 16 KiB application arena and pass BITE header/size/digest checks. Their interactive flows still need physical PicoCalc verification and dedicated behavior tests; they are not approved Depot downloads. The reproducible candidate inventory now contains 16 packages (nine original standalone apps plus seven first-party additions), with RADIX the only exact approved artifact.

### Library growth targets

1. Round out the existing first-party utility and productivity collection.
2. Add a compact set of original puzzle and arcade games to make the device fun out of the box.
3. Add education, programming and electronics reference apps that exploit the PicoCalc keyboard and screen.
4. Add creative tools and open-format document viewers.
5. Invite third-party applications through the existing Depot submission policy; maintainers review and approve exact artifacts individually.

Do not set arbitrary package-count quotas. A small, well-tested library is better than a large catalog of unverified binaries. The current 7.0 Depot limits (16 entries, 8 KiB manifest, 1 MiB per package) are hard constraints for this firmware. A future catalog pagination or format expansion requires a separately versioned client/manifest design and cannot be assumed to work on 7.0.1.

## Application acceptance contract

Every proposed catalog entry must include:

- Stable application ID, display name, semantic version and short description.
- Genre/category, maintainer/publisher and supported board/firmware range.
- Required ABI version and capability mask; optional capabilities handled safely.
- Exact BITE artifact, byte size, SHA-256 and immutable source/provenance reference.
- Source code and build instructions, or explicit documented reason source is unavailable.
- SPDX license identifiers and third-party notices; no unclear redistribution rights.
- Host tests for normal, boundary, malformed-input and failure paths.
- BITE packer validation and size/arena budget checks.
- Physical PicoCalc test for install, launch, normal use, exit, SD integrity and removal/upgrade behavior.
- Explicit disclosure of file writes, network use, permissions and data retention.
- No telemetry, tracking, hidden network activity, bundled commercial IP, deceptive behavior or destructive surprises.

BITE native code is not sandboxed and executes with firmware privileges. Depot review is a practical curation process, not a security guarantee. Never automatically install, update, execute or overwrite an app. Preserve user data and require explicit confirmation for state-changing actions.

## Satchel Store requirements

The macOS Store is a desktop client and maintainer workbench, not a replacement for Depot or the on-device package manager.

- Read the canonical approved catalog and display app details, categories, versions, compatibility, provenance, license and digest.
- Browse/search/filter the library; distinguish approved, candidate, withdrawn and locally installed states.
- Download exact immutable artifacts and independently verify size and SHA-256.
- Build applications through the same SDK/packer contract; do not maintain a second package format.
- Validate metadata, ABI/board/firmware requirements, package limits, licenses and source provenance before submission.
- Prepare submission bundles for the existing authenticated review workflow; uploads never auto-approve or publish.
- Compare installed and available versions; updates/removals always require user confirmation and preserve recoverability.
- Work offline with cached catalog metadata and clearly show freshness.
- Keep credentials in macOS Keychain; never store secrets in repository files or logs.
- Support Intel/Apple Silicon only where the actual Xcode project and CI validate it; do not claim compatibility without builds.

The original Satchel Store Xcode project was not found on the Studio, LightSide, Neptune backup or in the related GitHub repositories. The earlier claim that a runnable Xcode project already existed was unsupported. Satchel Store 0.1.0 has therefore been created as a new native SwiftUI application in `store/macos/SatchelStore/`, using the actual approved Depot manifest and the existing SDK CLI. It opens directly in Xcode via `Package.swift`. The existing PicoWare Publisher Companion remains a separate product and was not repurposed.

## SDK and developer experience requirements

- One documented quick start from a clean macOS/Linux development host.
- Pinned compiler/toolchain and Pico SDK versions with checksums and license notices.
- `satchel new`, `satchel build`, `satchel test`, `satchel inspect`, `satchel package` and `satchel validate` command workflow (CLI names provisional).
- Examples covering text UI, file I/O, graphics, audio, input, cooperative yield and optional network capabilities.
- ABI probe apps and compatibility matrix generated from the actual header/loader contract.
- The current BITE packer emits a zero required-capabilities mask by design; apps must check optional API pointers and runtime capability bits before use. Candidate metadata records capabilities used, not loader-enforced requirements.
- Repository helper `tools/satchel` provides `new`, `build`, `inspect`, `validate` and `test` commands without flashing firmware or publishing packages.
- Reproducible BITE package metadata and deterministic builds where toolchain permits.
- Host simulation/mocks for most application logic; physical testing remains mandatory for release approval.
- No unsupported API promises, sandbox claims or automatic firmware modification.

## Phased execution

### Phase A — consolidate and inventory

- Establish this repository as the canonical Satchel home and update repository identity/links.
- Inventory current firmware, SDK, Depot, standalone apps, Store project, build scripts, release records and all duplicate/stale worktrees.
- Record one authoritative path and status for every component; do not delete historical copies during inventory.
- Reconcile the 7.0.1 stable tag and maintenance branch without rewriting them.

### Phase B — make the SDK independently usable

- Build all SDK samples and ABI probes on a clean host.
- Add a starter template, metadata schema, package inspector and one-command developer workflow.
- Test all supported target/ABI combinations and document limitations.

### Phase C — operational Depot

- Keep the approved catalog as the sole source of truth.
- Add a catalog linter and package admission checks for metadata, hashes, ABI, board, firmware, size and license.
- Add categories/search metadata without changing the released 7.0 manifest schema unexpectedly.
- Exercise offline catalog generation and on-device install/update/remove with scratch media and preserved existing files.
- Keep public hosting, private LAN kiosks and FTPS quarantine as separate trust boundaries.

### Phase D — consolidate Satchel Store

- Locate the existing Xcode project and verify its current state before migration.
- Migrate the actual project and tests into `store/macos/` with history/provenance preserved.
- Connect it to the real catalog and SDK tooling; implement offline cache, package validation and submission preparation.
- Build and test on the supported macOS configurations; no release until explicitly approved.

### Phase E — grow the application library

- Promote existing standalone utilities after per-app requalification.
- Build the next small batches from the genre slate: productivity, calculators/reference, games, education/programming, creative tools, document/data tools and hardware diagnostics.
- Keep source, licenses, tests and evidence alongside every app.
- Submit exact artifacts for maintainer approval; update the curated manifest only after approval.

### Satchel Store 0.1.0 implementation status (January 2, 2027)

- Native SwiftUI macOS application, minimum deployment target macOS 13.
- Three-column catalog browser with category selection, search and application details.
- Bundled offline catalog plus HTTPS refresh from the Satchel ecosystem development branch.
- HTTPS package downloads, exact size and SHA-256 verification, BITE v1/v2 structural validation and 16 KiB arena check.
- Verified packages saved under `~/Downloads/Satchel Depot/`; conflicting files are never overwritten.
- Developer Tools panel can select the repository checkout and a C source file, then invoke the existing `tools/satchel build` workflow.
- No PicoCalc SD writes, installation, package submission, catalog approval, signing or publishing in this preview.
- Four Swift unit tests pass. Local release `.app` bundle builds, passes ad-hoc signature verification and launches on the Mac Studio. RADIX 1.0.0 live download was independently checked: 884 bytes and exact approved SHA-256.
- Universal arm64 + x86_64 build script and macOS CI workflow are now implemented; local dual-architecture compilation is verified.
- Universal arm64 + x86_64 build and CI are implemented. The Mac Studio has a valid Developer ID Application identity; a hardened-runtime Developer ID-signed universal build was verified. Gatekeeper correctly rejects it as unnotarized. A `notarize.sh` workflow now submits through an existing notarytool Keychain profile, staples, validates and re-packages the app. No notarytool profile is currently configured, so public end-user release is blocked only on establishing that Apple notarization credential profile.
- More catalog entries, project creation and any device-install workflow remain future milestones.

## Guardrails and release boundaries

- Satchel/OS 7.0.1 and earlier golden releases remain intact.
- Do not change firmware, ABI, BITE format, approved catalog entries, public endpoints, signing/publishing workflows or physical media without a separate scoped review and approval.
- Ecosystem improvements are isolated from stable firmware maintenance.
- Do not publish a package just because it builds or passes host tests.
- Do not bundle proprietary games, ROMs, fonts, media or other commercial IP. Use original assets, public-domain works with verified provenance, or compatible open licenses.
- No telemetry, advertising, mandatory accounts, payment system or commercial lock-in.
- Prefer local-first and offline operation; optional network use must be visible and bounded.

## Current verified baseline

- Satchel/OS 7.0.1 is the current golden release.
- `tools/sdk/` contains a working freestanding ARM application SDK, sample apps, ABI probes and BITE packer. The SDK build was run successfully on the Mac Studio during ecosystem inventory.
- `tools/hub/depot-approved.json` currently records RADIX 1.0.0 as the first approved Depot package.
- The standalone source collection contains several additional first-party applications, but their presence is not equivalent to Depot approval.
- Satchel Store's Xcode project has not yet been located in the searched Mac Studio developer/application directories; it must be recovered from the earlier project workspace or another authorized machine before migration. Do not replace it with a new mockup.
