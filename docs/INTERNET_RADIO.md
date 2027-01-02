# Radio — historical Satchel/OS 5 implementation notes

This document records the original feature implementation. For current firmware usage and compatibility, consult the 7.0 Handbook.

On a Pico 2 W, enter `radio` at the shell. The 320×320 radio face opens
without requiring Wi-Fi. Choose a station and press Enter or Space. If necessary,
Radio attempts the saved Wi-Fi network; if unavailable, return to the shell and
use the Wi-Fi setup commands. The Offline demo entry requires the bundled
`/MUSIC/RADIO.MP3` file, not Wi-Fi.

| Key | Action |
|---|---|
| Left / Right or H / L | Tune to previous / next station |
| Enter / Space | Play selected station |
| + / - | Increase / decrease volume in 10% increments |
| P | Preset list, arrows to navigate, Enter to select |
| A / E | Add / edit station, Enter accepts each field, Esc cancels |
| D | Delete selected station (confirmation) |
| F | Toggle favorite |
| I | Import and replace from RADIO.IMP (confirmation) |
| X | Export to RADIO.EXP |
| R | Clear station library and reset volume (confirmation) |
| Esc | Stop streaming or leave Radio |

Radio supports direct plain HTTP MP3 streams; HTTPS, playlists, AAC, and chunked
transfer encoding are unsupported. Direct command `radio http://host/path`
remains supported. The stream engine retries short network outages up to three
consecutive attempts, displays metadata where available, and returns to the
Radio face after a terminal error instead of exiting the application.

## Station files

The library is stored atomically as `/RADIO.CFG` on the FAT SD card. An export
is written to `/RADIO.EXP`; copy it as `/RADIO.IMP` to import. Format: tab-separated
ASCII; first line RADIO1, volume (0–100), selected index (zero-based; the count
selects Offline demo). Following lines: favorite (0 or 1), name, direct HTTP
MP3 URL. Maximum 20 entries, 24-character names, 192-character URLs. The whole
import is validated before replacing the library. Use LF or CRLF line endings.

No third-party stations are preloaded. Add individually authorized direct HTTP MP3
streams using A or import your own station list. Respect provider terms and content
rights; the software provides a generic tuner, not a streaming service.
The offline demo and two included music tracks are the public-domain Open Goldberg Variations recordings by Kimiko Ishizaka (CC0-1.0). See MUSIC/RADIO.TXT and licenses/MEDIA-PROVENANCE.json.

The development UF2 and SD fixture must pass emulator qualification and the
release budget review before any new physical flash.
