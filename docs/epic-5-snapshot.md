# Epic 5 player snapshot protocol

The v1 snapshot is a 140-byte, little-endian projection of one actual
player tribe. It fits in a single ESP-NOW payload. This codec has no transport,
discovery, authentication, save, or UI responsibilities. It never serializes
native structures or a device save. The caller supplies a provisioned opaque
tribe ID and a nonzero revision. A snapshot is unavailable until the chief
has a chosen archetype. Remote snapshots are read-only and never become
locally authoritative save data.

| Offset | Bytes | Field |
| --- | --- | --- |
| 0 | 4 | ASCII `GVRS` |
| 4 | 2 | Protocol version, 1 |
| 6 | 2 | Content version, 1 |
| 8 | 8 | Nonzero opaque tribe ID |
| 16 | 4 | Nonzero snapshot revision |
| 20 | 1 | Readiness, 0–100 |
| 21 | 1 | Camp tier, 0 bedrolls, 1 village, 2 fortified |
| 22 | 2 | Total frame size, 140 |
| 24 | 112 | Four stable leader positions, 28 bytes each |
| 136 | 4 | CRC-32/ISO-HDLC of bytes 0–135 |

Each leader position contains an 8-bit role, a zero reserved byte, 16-bit
base warband power, 32-bit population, 32-bit trained follower count, and four
32-bit trained follower counts in Melee, Ranged, Stealth, Magic order.
Role IDs 1–4 follow the same order and match the Inner Circle archetypes.
Role 0 denotes a vacant position, whose remaining fields must all be zero.
Position 0 is the chief and cannot be vacant. Chosen leader roles must be
unique. A present leader has at least one member, power in 10–51, fewer
trained followers than population, and role counts summing exactly to the
trained count. Population includes the leader. Base power excludes temporary
combat passives and die rolls.

The encoder checks the snapshot and buffer capacity before writing. The
decoder requires exactly 140 bytes, matching versions and length, a valid
checksum and valid fields. Failure leaves the caller's output unchanged.
Unknown versions are rejected. Protocol and content versions evolve
independently of save versions.

CRC detects accidental corruption and provides no authenticity. The transport
must establish peer trust and bind the tribe ID to that peer before accepting
any snapshot. The session layer must handle stale revisions, replay,
duplicate IDs, reconnection and revision rollover. The wire ID must never be
a Wi-Fi password, OTA credential, hardware secret or raw device identifier.
No player names, timestamps, credentials, save keys or raw save records are
included.
