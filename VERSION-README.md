# Version source of truth

The repository root `VERSION` file on the historical `main` source line is retained as `5.0.0` for compatibility with the legacy firmware tree and its release automation. It is **not** the current Satchel/OS release or SDK version.

Current product/version authorities:

- Firmware golden release: `v7.0.1` (Satchel/OS 7.0.1).
- Current firmware maintenance source: `develop/satchel-7.0`, whose `VERSION` is `7.0.1`.
- Application SDK target: Satchel/OS 7.0.x.
- Application ABI: v3 (`MAPP_API_VERSION`).
- BITE package format: v2 (`MAPP_FORMAT_VERSION`).

ABI and package-format versions are independent of the OS release number. Do not change the historical root `VERSION` to 7.0.1 without also migrating the root firmware source and auditing release automation; doing so now could mislabel legacy firmware as the current golden release.
