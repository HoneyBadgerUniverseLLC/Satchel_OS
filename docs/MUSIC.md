# Music

Feature introduced in Satchel/OS 5 and retained in the 7.0.1 product line.
On Pico 2 or Pico 2 W, enter music (or mp3) at the shell.
Music scans /MUSIC for MP3 files; copy your own MP3s onto the SD card using a
computer. Long filenames are displayed up to 32 characters. The player handles
up to 64 tracks per folder; use music /OTHERFOLDER for additional folders.
Arrow keys select tracks; Enter or Space plays. During playback Space pauses
or resumes, Left/Right skip to previous/next, +/- adjust the player volume,
Escape stops and returns to the library. Escape again returns to the shell.
R refreshes the folder. The progress indicator measures file bytes consumed
by the decoder, not elapsed time. MP3 files are decoded locally; no Wi-Fi needed.
The three sample recordings are Kimiko Ishizaka’s Open Goldberg Variations (CC0-1.0); see `licenses/MEDIA-PROVENANCE.json` for the exact files and SHA-256 checksums.

Local playback temporarily uses the PicoCalc hardware SPI peripheral for fast
SD reads. Card initialization and ordinary file access keep the conservative
GPIO transport; CRC and timeout recovery can fall back to GPIO. Playback
restores that transport on exit. Serial diagnostics report decoder timing and
missing samples. Verify the audio jack and physical SD card independently.
