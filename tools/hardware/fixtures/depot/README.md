# Depot HTTPS hardware qualification fixtures

These are deliberately inert, synthetic native BITE test payloads for the
Satchel/OS 7 Pico 2 W qualification. Do not execute any fixture. They are
not curated packages, submissions or entries in the public Depot catalog.

The two 132-byte BITE artifacts were built against the Satchel SDK from
the accompanying C sources (return codes 0 and 1). badabi.bite is v2.bite
with its little-endian 32-bit ABI value at offset 60 set to 0xffffffff;
it must be refused. The fixture manifests will use commit-pinned raw
HTTPS URLs and exact digests except for the intentionally bad-hash case.
