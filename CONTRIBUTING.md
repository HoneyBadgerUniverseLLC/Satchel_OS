# Contributing to Satchel/OS 7

## Contribution target

Use `develop/satchel-7.0` as the base branch for code contributions; branch from it in your fork and target it in your pull request. Do not target a stable release branch without maintainer agreement. The stable `main` branch requires pull requests for everyone, including the maintainer; force pushes and deletion are blocked. Existing CI and review requirements apply. Releases and golden versions remain maintainer decisions. For common guidance, see the [shared contribution policy](https://github.com/HoneyBadgerUniverseLLC/.github/blob/main/CONTRIBUTING.md).

This independently maintained project welcomes small, verifiable improvements. No support or review timetable is promised.

- Start with the README and technical documentation. Fork and branch from the 7.0 maintenance branch, not the older source on main. The final major release is complete; prefer bug fixes, correctness, documentation and focused regression tests. See [the handbook](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/HANDBOOK.md) and [developer guide](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/develop/satchel-7.0/docs/CONTRIBUTING.md).
- Describe the problem, reproduction, expected result and affected platform.
- Preserve target distinctions and the versioned module ABI; run host tests and build all three firmware targets. Report real hardware checks separately from host tests; preserve historical MIT and third-party notices.
- Include a regression test where practical. Report commands actually run, results and limitations; update documentation alongside behavior changes.
- Do not submit secrets, private records or material without redistribution rights. Preserve existing license and provenance notices.
- Open a focused pull request against `develop/satchel-7.0`. Formal releases remain a separate maintainer decision.

For independent maintenance or a fork, begin with the documented build/test path and repository history, subject to applicable licenses.
