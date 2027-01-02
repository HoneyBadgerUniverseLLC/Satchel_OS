# Legacy Hub app template (pre-7.0)

> This template is retained for existing projects that use the earlier Hub `PICOOS` workflow. For new Satchel/OS 7.0.x applications, use [`applications/community/.template`](../../../applications/community/.template/) and the [current developer submission guide](https://honeybadgeruniverse.com/Satchel-for-PicoCalc/submit.html). The current SDK targets ABI v3 and BITE format v2.

# An app for Satchel/OS on the PicoCalc

This repository is a ready-to-use Satchel/OS app: it builds an installable
`.bite`, runs the same source on your desktop, and publishes a release that
the package manager can find.

## Build and try it

```sh
git clone https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc.git PicoOS
make PICOOS=PicoOS sim     # see it run here
make PICOOS=PicoOS         # build/myapp.bite
```

Copy `build/myapp.bite` to `/apps/` on the PicoCalc's microSD card and it
appears in the launcher.

## Make it yours

| File | What to change |
| --- | --- |
| `PicoOS.json` | App name, title, description, entry source |
| `src/myapp.c` | The app itself - start with `mapp_main` |

The ABI reference, including the graphics and audio calls this template
uses, is [`tools/sdk/README.md`](https://github.com/HoneyBadgerUniverseLLC/Satchel-for-PicoCalc/blob/main/tools/sdk/README.md)
in the Satchel/OS repository.

## Publish

1. Add the `picoos-app` topic to this repository (Settings → Topics).
2. Tag a release: `git tag v1.0.0 && git push origin v1.0.0`.

The included workflow builds the `.bite`, renders a screenshot with the
simulator, and attaches both to the release. On the PicoCalc 2 W:

```sh
mpkg update
mpkg list
mpkg install myapp
```

`mpkg install` checks the staged BITE header against the running firmware
and asks for confirmation before installing native code; use `--trust` only
in scripted installs you already control. An offline copy can be built with
`tools/hub/offline_catalog.py` and selected with `mpkg catalog /HUB/index.json`.

## Notes

- `.bite` files are native code with the same privileges as the firmware.
  Only install apps you trust. The indexer publishes a SHA-256 digest and
  self-declared repository metadata; a digest verifies file integrity, not
  the publisher's identity.
- Keep the surface at 160×160 or smaller so the app also runs on the
  RP2040 build, which has far less free RAM.
