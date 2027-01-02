# Repository security and development instructions

Follow [HBSS.md](HBSS.md) and its linked portfolio standard. Preserve existing project conventions and instructions. Apply security controls proportionately and record verification evidence; do not claim unverified guarantees.

Follow the [HB style standard](https://github.com/HoneyBadgerUniverseLLC/.github/blob/main/STYLE-STANDARD.md): straightforward code, concise READMEs, and complete documentation where needed.

## Development and release boundaries

The current golden firmware is Satchel/OS 7.0.1 on the `develop/satchel-7.0` maintenance line. The application SDK targets 7.0.x, ABI v3 and BITE format v2. These version numbers are independent. The repository default branch retains historical source and must not be treated as the current firmware build line.

Prioritize application ecosystem, SDK, Depot, Store, documentation and focused maintenance work. Preserve RASH, Burrows Micro, BITE ABI compatibility, user data, supported boards and all golden releases. Record exact build, test and hardware qualification evidence. Obtain James's approval before publishing firmware or promoting unqualified packages into the approved Depot manifest. Never claim physical qualification based only on compilation or host tests.
