# Satchel/OS 7.0 — Remote Console

Remote Console is an optional, locally approved read-only diagnostic session
for Pico 2 W. It is not Telnet, a public listener, or a remote RASH shell.
Offline boards have no Remote Console command. No autostart, listener on
the PicoCalc, unsolicited network connection, or settings/storage changes.

## Use (released 7.0; Pico 2 W hardware TLS qualification passed)

On a trusted private LAN, prepare a server certificate whose identity
matches the DNS hostname or IPv4 address entered on the PicoCalc. Install
its trusted PEM CA at /RCON.CRT on the SD card. It must be explicitly
installed by the owner; there is no /CA.CRT fallback, trust-on-first-use,
redirect or TLS verification bypass. Keep the host private key private.

From a locally authenticated interactive terminal on the host:

    python3 tools/hb-link/remote_console.py --bind 192.168.1.10 --port 8443 \
        --cert server.pem --key server.key --ops INFO POWER JOBS

Replace the example private IP with the host's actual LAN address. The
host binds only the specified private IPv4 (loopback is allowed for
local host tests), rejects public peers, and runs one session only.
Do not port-forward it or expose it publicly. The host operator chooses
an ordered list of one to 63 diagnostic operations before launch;
a STOP operation is appended. Local OS account authentication is the
host operator boundary, not a public login portal.

Connect Wi-Fi and verify the PicoCalc clock first. At its local RASH prompt:

    rconsole https://192.168.1.10:8443

Verify the displayed endpoint, press Y without Enter, then enter the
32-character lowercase hexadecimal pairing token shown in the host
terminal and press Enter. Input is masked; never place the token on the
command line, in an SD file, or in a URL. Use the physical keyboard or
a trusted locally attached USB console. Esc or Ctrl-C stops. The
session closes after STOP, refusal, timeout, or local cancellation.
Do not reuse or share the token; launch a fresh host process for a
new session. The host does not claim STOP receipt was acknowledged.

## Protocol and limits

Verified TLS with a dedicated trust anchor and hostname checking; only
RFC1918 destinations, no plaintext or automatic reconnect. One bounded
HTTP/1.0 POST per exchange to /hbrc/v1/exchange. The Authorization Bearer
header is protected by TLS, never sent before certificate verification.
One random 128-bit pairing token, compared with constant-time comparison
on the host, used only during the sequence-bound session. No credentials
are stored on the device; token and request buffers are explicitly
cleared. No token or arbitrary request text is logged by the host.

The host requires canonical header, content length and report format;
the device requires exact 200 header, exact length, a single frame of
at most 24 bytes, authenticated TLS close_notify, and sequential request
numbers 1..64 without wrap. Reject wrong identity/CA, invalid token,
stale/replayed sequence, redirects, extra response bytes, incomplete TLS
close and any unknown operation. No arbitrary command arguments.

Initial report: HBRC/1 0 HELLO. Then the host sends HBRC/1 SEQUENCE OP.
The device responds on the next exchange with a strictly bounded numeric
report, no arbitrary text. The four operations are:

- INFO: firmware version, uptime, free heap and system/app handle counts.
- POWER: battery percentage (or -1 unavailable), charging flag, fixed
  CPU clock and session power profile.
- JOBS: aggregate counts by scheduler state (no filenames/reminder text).
- STOP: close the approved session.

The device allows a maximum 180-second session, 10-second exchange
deadline including DNS/TCP/TLS, a 30-second confirmation deadline and
90-second masked-token prompt. Host expiry is 180 seconds from launch,
15 seconds between accepted exchanges, at most eight wrong-token
attempts. Local cancellation is checked during DNS, TCP, TLS send/receive
and between operations. Network worker activity, pending NTP, shell
output capture, disconnected Wi-Fi, absent RTC or missing CA refuse
launch. Foreground diagnostics do not dispatch background shell jobs.

## Qualification

Portable host unit checks and a loopback TLS fixture test exact framing,
wrong CA and hostname, wrong token, replay, expiration, bounded
operations, schema privacy, canonical response and authenticated TLS
close. These are not proof of wireless hardware acceptance. CI must
build all supported boards with unchanged existing size/quality gates.
Physical tests: approved session, wrong token/CA/name, replay,
truncation, cancel/deadline, no leaked handles, no token in history or
output, networking recovery, SD integrity, cold boot and LCD/keyboard
owner observation. The release was qualified and published; the test criteria above remain useful for maintenance regression.


## December 27 qualification result

The exact CI-green Pico 2 W candidate `33dd7cc` passed a real
authenticated TLS session, missing CA, local approval refusal, wrong
token/CA/name, replay, truncation, cancellation and stall deadline
tests. Temporary dedicated CA verified by readback and removed after
testing, original CA and network preferences preserved. No token found
in USB output or shell history; no leaked handles or heap fragmentation.
See [hardware qualification](qualification/7.0-ALPHA-HARDWARE.md) for
test limits and [final qualification](release-7.0/FINAL-QUALIFICATION.md) for whole-system release acceptance.
