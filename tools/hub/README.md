# Satchel/OS Hub

Legacy topic-based Hub tooling for producing candidate catalogues and optional private review galleries. This is not Satchel Depot and not an approved submission route. GitHub Pages is not configured for the official Depot; do not enable its public gallery as a storefront. See [the Depot policy](../../docs/SATCHEL-DEPOT.md).

```
indexer.py         discover app repositories, read releases, emit index.json
gallery.py         render a static HTML gallery from that index
offline_catalog.py verify an index + artifacts into an SD catalogue directory
mpkg_check.c       feed an index to the firmware's own parser (cross-check)
template/          a starter repository that builds, screenshots, and releases
test_hub.py        indexer, gallery, offline catalogue and C cross-check tests
```

## How legacy topic-based candidate indexing works

1. A developer creates a repository from [`template/`](template) and adds
   the **`picoos-app`** topic.
2. Tagging `v1.0.0` runs that repository's own workflow: it builds
   `NAME.bite`, writes `NAME.bite.sha256`, renders a screenshot with the
   simulator, and attaches all three to a GitHub release.
3. Our scheduled workflow discovers the topic, indexes every release asset,
   and builds `index.json` plus a gallery. Deployment to Pages is optional.

For an independent fork (not official Depot), to publish a generic Hub enable GitHub Pages with GitHub Actions as its source, then set
the repository Actions variable `ENABLE_PAGES` to `true`. The hub workflow
publishes the catalogue and documentation together; the installer is at
`/flasher/` relative to the site root.

Nothing is uploaded to us and no account is needed beyond GitHub.

## Installing from a hub

On a Pico 2 W with a card and Wi-Fi configured:

```sh
mpkg repo https://<owner>.github.io/<repo>/index.json
mpkg update
mpkg list
mpkg install shmup          # native BITE asks for confirmation; --trust skips it
```

For an offline SD catalogue, build a directory containing `index.json` and
the artifact files, copy it to the card (for example `/HUB`), and select it
without network access:

```sh
python3 tools/hub/offline_catalog.py \
  --index build/index.json --artifacts ./downloads --out build/offline
# copy build/offline to /HUB on the SD card, then on the Pico 2 W:
mpkg catalog /HUB/index.json
mpkg list
mpkg install shmup --local --trust
```

`offline_catalog.py` validates the index with the same rules as the
firmware, checks each artifact's declared size and SHA-256 before writing,
refuses existing destinations, rejects symlinks that escape the input
directory, and removes files created by a failed run. It never executes an
artifact.

Other builds keep the shell-only stub; `mpkg` is compiled out of them
entirely, so the non-Wi-Fi images gain nothing in size from this.

## Building an index locally

```sh
python3 tools/hub/indexer.py --repo alice/shmup --repo bob/themes --out build/index.json
python3 tools/hub/gallery.py --index build/index.json --out build/hub
python3 tools/hub/test_hub.py
```

`GITHUB_TOKEN` raises the API rate limit. `--no-download` trusts only
published `.sha256` sidecars; the default hashes the artifact itself,
because the firmware rejects an index entry that has no digest.

## Why a digest is mandatory

`core/mpkg.c` refuses any package whose `sha256` is missing or malformed, so
an unsigned entry disappears from `mpkg list` with no error message. The
indexer and `validate()` enforce the same rules, and `test_hub.py` proves it
by loading generated output through the firmware's own C parser via
`mpkg_check`.

The indexer also records the repository owner and URL as optional
`publisher` and `source` fields. These are self-declared metadata: a digest
proves the downloaded file matches the index entry, not that the publisher
or index is authentic. The gallery labels this distinction, and native BITE
installs require explicit confirmation (or `--trust`) after the firmware
checks the staged header against its ABI, firmware version, architecture,
capabilities, and arena budget.

Existing applications tagged `mellivora-app` continue to be discovered. New applications should use `picoos-app`.

### Satchel Depot (7.0 stable)

Depot is the curated BITE catalogue, separate from topic-based discovery.
`depot-approved.json` contains only maintainer-approved exact entries;
the curated manifest is maintained separately from the legacy Hub. The existing gallery can be used for private reviewer previews only;
offline catalog tools work with that index. Human-facing access is solely
Telnet, Gopher and FTPS. HTTPS is the verified on-device delivery transport. See the
[submission policy](../../docs/SATCHEL-DEPOT.md) for review and the optional
private FTPS prototype. Do not automatically publish discovered candidates.

The optional `depot_retro.py` prototype provides an unencrypted, read-only
Telnet menu and Gopher directory on an explicitly selected private LAN
interface. No shell, login, arbitrary files or uploads; separate FTPS
quarantine remains the submission route. See the Depot documentation.
