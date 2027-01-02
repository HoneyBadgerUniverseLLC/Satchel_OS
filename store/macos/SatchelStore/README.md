# Satchel Store for macOS

Native SwiftUI desktop companion for the Satchel/OS ecosystem. This is an original implementation; no prior Xcode project was found in the available workstations or repositories.

## Current preview scope (0.1.0)

- Reads the bundled approved Depot catalog for offline startup.
- Refreshes the approved catalog over HTTPS.
- Browses/searches by category and application metadata.
- Downloads immutable BITE packages over HTTPS.
- Verifies exact byte size and SHA-256 before saving.
- Validates BITE v1/v2 headers, image bounds, entry point and the 16 KiB application arena.
- Refuses to overwrite a different file with the same destination name.
- Saves verified packages under `~/Downloads/Satchel Depot/`.
- Includes a developer panel that locates the Satchel repository and invokes the existing SDK CLI to build a selected C application.

This preview does **not** install packages to a PicoCalc, modify SD cards, submit applications, approve catalog entries, sign releases or publish packages. BITE native programs run with firmware privileges and are not sandboxed; the Store does not claim otherwise.

## Build and run

Requires Xcode 27.3 or later and macOS 13+. From this directory:

```sh
xcrun swift test
./build-app.sh
open ".build/Satchel Store.app"
```

Open `Package.swift` directly in Xcode to edit and debug the SwiftUI application. `build-app.sh` assembles a local unsigned `.app` bundle for development; it is ad-hoc signed for local launch only and is not notarized or ready for distribution.

## Next milestones

1. Expand Depot categories/metadata and artwork without changing the on-device manifest contract unexpectedly.
2. Add local application project creation, package validation and submission-bundle preparation.
3. Add safe device discovery and optional install only after the transfer protocol, backup, rollback and physical test gates are documented and implemented.
4. Add app-specific permissions/capability explanations; never imply that BITE code is sandboxed.
5. Add a release pipeline for universal macOS builds, signing, notarization and update delivery after owner approval.
