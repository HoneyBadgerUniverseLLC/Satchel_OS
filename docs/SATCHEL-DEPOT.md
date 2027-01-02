# Satchel Depot

Satchel Depot is the small, curated software repository for Satchel/OS 7.
Use it to find, install, update and remove native BITE applications.
The existing Hub index format, offline catalogues and mpkg command remain
compatible. No accounts or payments are needed to browse or install.

[Handbook](HANDBOOK.md) · [Device walkthrough](WORKFLOWS.md#8-install-an-approved-application-with-satchel-depot-pico-2-w)

Current status: the approved online catalog and private LAN Telnet, Gopher
and FTPS services are operational; public entry hosting is not deployed.
The first-party RADIX candidate was approved after exact byte/ABI, host
and Pico 2 W qualification. Applications may change independently of the
7.0 firmware. Discover apps through the retro kiosks or use the device
client; no public web storefront. Existing manually installed files are
not overwritten.

## Submitting an application

Have something useful, clever or just plain fun that runs on Satchel/OS?
You're welcome to submit it. No elaborate application process.

- Telnet and Gopher are the only human-facing discovery and information
  entrances. The sole submission route is the authenticated FTPS drop-off.
  Request connection details from the maintainer. Upload a uniquely named
  ZIP containing the app name, version, description, target board(s), BITE
  build, source/release link if available, license or redistribution
  permission, and special setup instructions. If source is unavailable,
  say so. Do not upload passwords or personal data.
  The prototype is private LAN-only, not public Internet access.
- Submit only software you have the right to distribute. Be upfront about
  SD writes, network access, permissions and any unusual requirements.
- No malware, hidden tracking, deceptive behavior, unauthorized data
  collection, destructive surprises or unauthorized copyrighted material.

## Review and approval

James reviews submissions as time permits. He may inspect the source and
license, rebuild, scan, verify the artifact's SHA-256, and test installation,
operation and removal on the applicable hardware. Native BITE applications
run with firmware privileges; no review can guarantee that an app is free
of defects.

Review is practical, not a formal certification. James may request changes,
decline an app, or remove one from Depot if it is unsafe, unreliable,
misleading, incompatible or otherwise unsuitable. There is no guaranteed
review time or obligation to accept a submission.

Only explicitly approved versions and exact verified artifacts enter the
curated catalogue. A new release or update must be submitted and reviewed;
An FTPS upload or a matching digest alone is not approval.
Pending uploads remain separate from the catalogue; nothing is executed,
unpacked automatically or published upon submission.

Depot is free to use and there is no submission fee. Keep submissions freely
redistributable under their stated license. Give credit where it belongs,
fix problems when you can, and keep it simple.

## On-device client (7.0 stable)

The package manager runs on Pico 2 W, including offline SD selection.
Use `mpkg catalog /HUB/index.json` for an offline selection, or configure an
approved HTTPS index with `mpkg repo URL` and explicitly run `depot refresh`
after connecting to Wi-Fi and setting the clock and CA trust anchor.
`depot [search]` opens the keyboard-driven BITE browser, with version,
installation status, metadata and explicit install/update/remove choices.
Existing BITE digest, ABI, board and staged rollback checks apply.
The Depot browser refuses unmanaged destination files, modified installed
files, ambiguous install state and unresolved staged copies. Do not
automatically run packages. The current backend limits a catalogue to
16 packages and 8 KiB JSON; packages are at most 1 MiB.

The 7.0 stable delivery backend is the raw HTTPS view of the maintainer's
approved manifest on the 7.0 maintenance branch. Configure it once after verifying
Wi-Fi, clock and CA trust:

```text
mpkg repo https://raw.githubusercontent.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/develop/satchel-7.0/tools/hub/depot-approved.json
depot refresh
depot
```

This is machine delivery only, not a web storefront or submission route.
Only James-approved exact entries belong in the manifest.
Use immutable commit-pinned HTTPS artifact URLs with exact sizes and
SHA-256 values. The released 7.0 client uses this maintenance catalog URL; the catalog can
change without modifying the released firmware. Never
expose an automatically discovered index as the curated Depot catalogue.


## Maintainer workflow

The curated source index is `tools/hub/depot-approved.json`. The Hub indexer may collect **candidates**, but its output is never
published automatically as Depot. Copy only the exact approved package
entry (version, artifact URL, size, SHA-256 and provenance) after review.
Keep the matching bytes, and build the optional offline catalogue with
`tools/hub/offline_catalog.py`; it verifies the bytes against the index.
No public web storefront or GitHub issue submission route. Verified HTTPS
remains the invisible on-device package delivery transport; it is not a
human entry point. The maintenance manifest above is the HTTPS delivery backend; the retro
kiosks and submission drop-off remain private LAN services. A separate
[public hosting plan](DEPOT-PUBLIC-HOST.md) preserves these entry rules;
no public host or DNS has been provisioned yet.

The private FTPS prototype uses `tools/hub/depot_ftps.py` and the pinned
dependencies in `tools/hub/depot-ftps-requirements.txt`. It requires an
explicit RFC1918 bind and peer subnet, TLS 1.2+, private configuration,
private certificate/key and a separate quarantine. Only authenticated
passive protected binary ZIP uploads are permitted. Existing files cannot
be replaced; read/list/delete/rename and active FTP are refused. Limits:
8 MiB/upload and 64 queued files. Nothing is automatically unpacked,
executed, approved or published. Choose a unique ASCII ZIP filename and
contact the maintainer if the queue is full. Credentials and private
access details are never part of this repository. Do not port-forward
or publish this prototype.

Local prototype verification (Dec 27, 2026): certificate-verified client
login, exact synthetic ZIP upload, rejected plaintext control/data and
overwrite/read/list/delete/rename/non-ZIP/active FTP, 8 MiB limit and
post-failure service responsiveness. `test_depot_ftps.py` is opt-in
against the private configuration. No firewall or public service change.

## Retro information services

An optional, read-only private LAN kiosk pairs a text-mode Telnet BBS
with a Gopher directory. Both show About Depot, the approved applications
loaded from the curated index at startup, and the submission instructions.
There is no remote shell, login, upload, binary download, arbitrary file
access, automatic approval or link following. Restart the kiosk explicitly
to refresh the approved snapshot. These protocols are unencrypted; never
send passwords or personal data through them. Submissions remain separate
via the authenticated FTPS quarantine only.

Start the standard-library-only prototype with explicit private IPv4
interface and subnet (example address, not a public endpoint):

```sh
python3 tools/hub/depot_retro.py --bind 192.168.0.10 --subnet 192.168.0.0/24 \
  --index tools/hub/depot-approved.json
```

Default nonprivileged ports: Telnet 2323, Gopher 7070. The Telnet menu takes
1/2/3 or Q followed by Enter; Gopher offers fixed text selectors /about,
/catalog and /submit. No firewall changes or public port forwarding.
The prototype is a separate unprivileged application process, not an OS
container or additional authentication boundary. Only trusted local
networks are appropriate. It does not auto-start on reboot.

Local qualification (December 27, 2026): both listeners on the selected
private IPv4 address, Gopher root and text selectors, unknown/traversal and
oversized selector rejection, Telnet menu and NVT option refusal, shell
command refusal, bounded input and eight-client shared capacity, service
recovery and unchanged approved index. Run the opt-in
`tools/hub/test_depot_retro.py` against a private listener for the
reproducible tests. FTPS remained separately available.
