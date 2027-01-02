# Satchel/OS release history and evidence

[Handbook](HANDBOOK.md) · [Changelog](CHANGELOG.md)

## Current stable and golden release

Satchel/OS **7.0.1** (January 1, 2027) is the maintenance release of the final major version. It corrects SD SPI CRC negotiation and bounds nested interpreter stack use. The exact version-stamped Pico 2 W UF2 passed the emulator and physical persistence smoke qualification.

- [Golden release designation and exact checksums](release-7.0/7.0.1-GOLDEN.md)
- [Official 7.0.1 release](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v7.0.1)

- [Maintenance release notes](release-7.0/7.0.1-RELEASE-NOTES.md)
- [Qualification](release-7.0/7.0.1-QUALIFICATION.md)
- [Build and corresponding source](release-7.0/7.0.1-BUILD-SOURCE.md)

Designated the current golden baseline by the owner on January 1, 2027. The original 7.0.0 and all earlier golden releases remain intact.

## Original 7.0.0 golden release

Satchel/OS **7.0.0 was published December 27, 2026**,
after the exact Pico 2 W candidate passed Alpha and Beta qualification.
The owner confirmed physical dim/wake, LCD and keyboard checks, and a
final cold boot. This is the final planned major release; 7.0 maintenance
means bug fixes and documentation, not an eventual v8.

- [Official 7.0.0 release](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v7.0.0)
- [Release notes](release-7.0/FINAL-RELEASE-NOTES.md)
- [Final qualification record](release-7.0/FINAL-QUALIFICATION.md)
- [Final build and corresponding source](release-7.0/FINAL-BUILD-SOURCE.md)
- [Alpha hardware results](qualification/7.0-ALPHA-HARDWARE.md)
- [Beta regression evidence](qualification/7.0-BETA.md)
- [Beta preparation record](release-7.0/BETA-QUALIFICATION.md)

The release-time records are deliberately retained verbatim. References
to pending approval or an empty approved Depot are observations **at the
time of qualification**, not the current release or Depot status.
The stable release was authorized and published. RADIX was subsequently
approved in the maintenance catalog; the human-facing retro services
remain private LAN services. The [Depot policy](SATCHEL-DEPOT.md) is the
current operational guidance, not the qualification snapshot.

Three firmware UF2s remain the original CI outputs of source commit
`33dd7cc5882aee9c7ac73b20a512335657c403fb`, unchanged from beta.1. The
released source tag adds documentation, host-only regression and release
workflow notes. The 7.0.0 tag is not moved for documentation refreshes.
The main GitHub landing page identifies 7.0, but main retains older source;
use the 7.0 maintenance branch for live documents and source work. Pico and
Pico 2 were build/size/UF2 tested, not physically qualified on the exact
7.0 release. The original short internal Beta does not establish independent
community or overnight testing.

## Earlier releases and plans

| Release | Historical documents |
| --- | --- |
| [6.0.0](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v6.0.0) | [Notes](release-6.0/RELEASE-NOTES.md), [file apps hardware](qualification/6.0-FILE-APPS-HARDWARE.md) |
| [5.0.0](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v5.0.0) | [Notes](release-5.0/RELEASE-NOTES.md) |
| [4.0.0](https://github.com/HoneyBadgerUniverseLLC/Satchel_OS/releases/tag/v4.0.0) | [Notes](release-4.0/RELEASE-NOTES.md), [qualification](release-4.0/QUALIFICATION.md) |
| 3.2 | [Notes](release-3.2/RELEASE-NOTES.md) |

The [7.0 roadmap](SATCHEL7-IDEAS.md) and [6.0 roadmap](SATCHEL6-ROADMAP.md)
are history, not work orders. Other historical records live under
qualification/ and release-*/. Keep previous source and release grants,
notices and firmware artifacts intact.
