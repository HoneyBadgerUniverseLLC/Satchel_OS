# Satchel/OS 7.0 — Remote Console

The Remote Console starts as optional owner-authorized diagnostic
administration for Pico 2 W. Offline boards will remain unchanged.
It is not Telnet, a public listener, or an arbitrary remote shell.
The separate Depot retro entry services are not an administration
channel.

## First implementation step

`picocalc/src/core/remote_console.h` is a pure bounded frame parser
with host tests. It accepts exactly one ASCII frame per authenticated
request: `HBRC/1 SEQUENCE OP\n`, up to 24 bytes, sequence 1 through 64,
exactly the next expected sequence. No arguments or raw shell strings.
The four reserved operations are:

- INFO: version, uptime and basic resource counts only.
- POWER: battery, fixed-clock and power-profile diagnostics only.
- JOBS: aggregate task counts/state, not file names or reminder text.
- STOP: close the approved session.

The codec has no network, storage, dispatcher, or authentication
implementation. Parsing a valid frame is **not** proof of authorization.

## Transport and session gates

1. Explicit local launch and confirmation of the host, trusted
   certificate identity and short session scope. No autostart, background
   accept loop, server port on the device or public exposure.
2. Outbound certificate-verified HTTPS (existing mbedTLS client as the
   foundation, not HTTP or a TLS bypass). No redirects, no query-string
   secrets, no self-signed fallback. A private LAN host is the first
   intended target; it must verify the client session and authenticate
   its operator. Server certificate validation is not client authorization.
3. Pairing/session authorization via an unpredictable short-lived
   secret, entered locally without echo, history, SD storage, URL or
   log exposure. The transport must be extended for protected credentials
   before activation; no plaintext fallback. Do not implement custom
   encryption. Host credentials and peer identity must be independent
   of the sequence counter.
4. Bounded session (64 operations, short idle and total deadline),
   strict next-sequence checks within the authenticated session, one
   foreground operation at a time, local Esc abort and clean socket/heap
   teardown on error. No polling if disconnected, no repeat of prior
   commands or automatic reconnect. All reports are allowlisted and
   use fixed-size buffers; no RASH evaluation, GPIO or file writes.
5. CI: valid/invalid/canonical/noncanonical frame, replay/stale sequence,
   TLS wrong host/CA/expired/truncated response, credential refusal,
   cancellation, timeouts, bounds, response privacy, capability gating.
   Pico 2 W hardware: memory/stack headroom, watchdog, local key response,
   coexistence with SD/Navigator, connection teardown and offline boot.

Only after these gates pass can a user-facing remote diagnostic command
be enabled, still off by default. Any future mutating administration
requires its own explicit allowlist and local confirmation.
