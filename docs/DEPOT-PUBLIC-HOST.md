# Satchel Depot — separate public host plan

Status: proposed; not deployed. The existing private LAN prototype remains
unchanged. No router port forwarding, public exposure of Dreadnought, or
hosting purchase is authorized by this plan.

## Public service

Use a small, dedicated Linux VPS with its own public address and a proposed
hostname of `depot.honeybadgeruniverse.com` (DNS not configured yet). Keep
management and submission credentials separate from all HBU machines,
accounts, and repositories. A dedicated low-privilege service account for
each daemon, resource limits, and a deny-by-default host/provider firewall
are required.

- Telnet (TCP 23) and Gopher (TCP 70): read-only, fixed text kiosk with
  information, approved applications and submission instructions. Never
  offer a shell, login, arbitrary filesystem access or secret collection.
  Bound sessions, input, replies, connection rate and concurrent clients;
  publish only a validated, sanitized approved index snapshot.
- Explicit FTPS (TCP 21 plus a small configured passive data port range):
  authenticated, TLS-encrypted control and data, no plaintext fallback.
  Use a trusted certificate for the public hostname, isolated per-submitter
  credentials/quotas, exclusive ZIP creation and upload-only quarantine.
  Deny list, read, rename, overwrite, delete, active mode and traversal.
- Administration: restricted management access, separate from these public
  services. No HTTP storefront, GitHub issue intake or HTTP upload form.
  The on-device package manager still uses verified HTTPS and immutable
  commit-pinned artifact URLs for delivery.

The existing Python prototypes deliberately require private RFC1918
interfaces and subnets. Do not remove those safeguards or simply forward
their ports. Public versions must be separately configured and qualified
on a staging host before enabling Internet listeners. No secrets or
private host addresses go into Git.

## Review and operation

FTPS uploads remain untrusted and separate from the published index. Never
extract, execute, or publish automatically. James inspects submissions,
checks distribution rights and builds/scans/tests appropriate exact
artifacts, and explicitly approves each version. Publish only a validated
entry with exact SHA-256 and size; update the read-only kiosk snapshot
after successful HTTPS verification. Keep quota and retention enforcement,
minimal security logs, OS/dependency patching and a documented shutdown
procedure. No third-party application is approved automatically.

## Before opening the service

1. James selects and authorizes a separate VPS/provider and hostname.
2. Prepare isolated public-service implementations and staging controls.
3. Validate positive and negative Telnet/Gopher/FTPS cases, including
   unauthorized access, malformed input, TLS trust, quotas, rate limits,
   reconnects, isolation, and no route from quarantine to publication.
4. Verify the exact approved HTTPS catalogue and package digests plus
   on-device installation and removal on Satchel/OS 7.
5. Obtain explicit approval for DNS/firewall changes and public launch;
   verify from an external connection and document endpoint availability.

No Satchel/OS firmware change, new major release, or modification of the
published 7.0.0 tag is needed for hosting.
