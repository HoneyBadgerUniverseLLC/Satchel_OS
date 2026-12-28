# Satchel/OS 5 onward: licensing policy

Licensing and attribution reference for Satchel/OS 5 onward, including the final 7.0 release. See the [7.0 build/source notes](release-7.0/FINAL-BUILD-SOURCE.md) for release-specific corresponding source. Original licenses and notices are unchanged.

- OS core, firmware and loader implementation: GPL-3.0-only.
- MIT is an additional permission only for the explicitly marked first-party SDK files, not a replacement of historical grants. The allowlist is tools/sdk/{abi_cap_probe.c,abi_import_probe.c,abi_layout_probe.c,app.ld,hello.c,Makefile,mapp_pack.py,plasma.c,probe_util.h,README.md} and picocalc/src/mapp.h. Historical terms are not revoked.
- MIT applies only to the listed files. Third-party code retains its original terms.
- GPLv3 commercial distribution requires matching corresponding source and, where applicable, installation information; a paid download does not override recipient rights.
- Distribute matching corresponding source, component-specific notices and applicable installation information with release artifacts.

- The HBU standalone apps are GPL-3.0-only (the original six have documented owner authorization; new 6.0 source files carry GPL-3.0-only SPDX headers). Source and build scripts: standalone-apps/.

- Clockwork Tech LLC confirmed GPLv3 coverage and commercial modification/redistribution for the queried PicoCalc LCD and keyboard reference files on December 24, 2026. Preserve copyright and attribution, indicate modifications and dates, include GPLv3, and supply matching corresponding source (including build/install scripts and applicable installation information). The confirmation is specific to the LCD and keyboard reference files.
- CYW43 host driver v2.0.0: MIT. The separately supplied WLAN/CLM firmware is not bundled in the release and is governed by its own terms.
