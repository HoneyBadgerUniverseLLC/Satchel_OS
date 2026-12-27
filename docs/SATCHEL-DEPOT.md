# Satchel Depot

Satchel Depot is the small, curated software repository for Satchel/OS 7.
Use it to find, install, update and remove native BITE applications.
The existing Hub index format, offline catalogues and mpkg command remain
compatible. No accounts or payments are needed to browse or install.

## Submitting an application

Have something useful, clever or just plain fun that runs on Satchel/OS?
You're welcome to submit it. No elaborate application process.

- Open a GitHub issue in the Satchel_OS repository with the app name,
  version, a short description, the target board(s) and a link to the
  source and release. Include the BITE build, license or redistribution
  permission, and any special setup instructions. If source is unavailable,
  say so.
- Alternatively, when the FTPS submission drop-off is available, upload a
  ZIP containing the same information and BITE file. Request the connection
  details from the maintainer. The LAN prototype is not public Internet
  access; use TLS and do not put passwords or personal data in your ZIP.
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
GitHub discovery, an FTP upload, or a matching digest alone is not approval.
Pending uploads remain separate from the catalogue; nothing is executed,
unpacked automatically or published upon submission.

Depot is free to use and there is no submission fee. Keep submissions freely
redistributable under their stated license. Give credit where it belongs,
fix problems when you can, and keep it simple.

## On-device client (7.0 development)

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

No curated public endpoint is provisioned by this development increment.
A maintainer-reviewed index can be built with the existing Hub tools using
only approved exact entries; never expose an automatically discovered
index as the curated Depot catalogue.


## Maintainer workflow

The curated source index is `tools/hub/depot-approved.json`. It starts
empty. The Hub indexer may collect **candidates**, but its output is never
published automatically as Depot. Copy only the exact approved package
entry (version, artifact URL, size, SHA-256 and provenance) after review.
Keep the matching bytes, and build the optional offline catalogue with
`tools/hub/offline_catalog.py`; it verifies the bytes against the index.
The existing gallery generator can render the approved index. A public
HTTPS catalogue and deployment remain a later, separate decision.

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
