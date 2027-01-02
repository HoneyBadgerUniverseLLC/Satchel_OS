# Satchel first-party application additions

This directory holds standalone application sources that build against the published Satchel BITE ABI. It is intentionally separate from the released firmware and from the approved Depot manifest.

| Application | Genre | Capability requirements | Status |
|---|---|---|---|
| ASCII Chart | Reference / developer utility | Display, keyboard | Candidate; host-tested and package-built, physical qualification pending |
| Morse Trainer | Education / audio | Display, keyboard, audio; timer/yield optional | Candidate; host-tested and package-built, physical audio qualification pending |
| Typing Tutor | Education / accessibility | Display, keyboard | Candidate; host-tested and package-built, physical qualification pending |

Build with `sh tools/hub/build_first_party_candidates.sh` and run host behavior checks with `sh applications/first-party/test-first-party.sh`. The script builds the nine existing standalone modules plus these three new applications and writes a 12-package candidate inventory only to `build/depot-candidates/`. It does not modify the approved Depot manifest, upload, publish, flash hardware or change firmware.

All new application code is GPL-3.0-only. The SDK and public ABI remain MIT. BITE applications execute with firmware privileges and are not sandboxed.
