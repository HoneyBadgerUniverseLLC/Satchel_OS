# Satchel/OS 5 onward: licensing policy

Approved by James for local development, 2026-12-23.

- OS core, firmware and loader implementation: GPL-3.0-only.
- MIT is an additional permission only for the explicitly marked first-party SDK files, not a replacement of historical grants. The allowlist is tools/sdk/{abi_cap_probe.c,abi_import_probe.c,abi_layout_probe.c,app.ld,hello.c,Makefile,mapp_pack.py,plasma.c,probe_util.h,README.md} and picocalc/src/mapp.h. History on Mac Studio credits only HBU author identities for these paths; no external code attribution was observed. Historical terms are not revoked.
- No unreviewed files inherit MIT merely by being in a directory. Third-party code and permissions remain unchanged.
- GPLv3 commercial distribution requires matching corresponding source and, where applicable, installation information; a paid download does not override recipient rights.
- Publication and commercial distribution remain blocked pending CYW43 WLAN/CLM redistribution permission, complete corresponding source, exact linked-file notices and product qualification gates in the audit. All changes are local.

- James confirmed HBU copyright ownership for the six standalone apps and authorized GPL-3.0-only on 2026-12-23. Matching source/build scripts live in standalone-apps/. No public station services are bundled.

- Clockwork Tech LLC confirmed GPLv3 coverage and commercial modification/redistribution for the queried PicoCalc LCD and keyboard reference files on December 24, 2026. Preserve copyright and attribution, indicate modifications and dates, include GPLv3, and supply matching corresponding source (including build/install scripts and applicable installation information). The private confirmation is retained separately. This does not cover CYW43 WLAN or CLM blobs.
- The pinned CYW43 host driver v2.0.0 is MIT; the separate vendor payload remains excluded from public distribution pending explicit scope/terms for both WLAN and CLM. Keep the separate partition design unchanged and never distribute the private combined QA image.
