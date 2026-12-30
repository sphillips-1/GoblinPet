# Rival discovery coordinator

`rival_discovery::Coordinator<Capacity>` connects the certificate handshake,
authenticated snapshot envelope and replay policy. It owns bounded memory and
has no UI, game-save, Wi-Fi or ESP-NOW dependencies. Each slot needs a distinct
`rival_handshake::Crypto` adapter because an exchange owns an ephemeral key.
Keep those adapters alive for the coordinator's lifetime. A duplicate or null
adapter leaves that slot unavailable.

Initialize with `begin(localCertificate)` after provisioning. Broadcast the
150-byte public `advertisement` periodically, pass received packets and their
six-byte radio source addresses to `receive`, and call `tick` regularly. The
radio callback sends unicast packets and must enqueue them without synchronously
reentering the coordinator. Call `publish` periodically with the current valid
local snapshot. `receive` returns true only for a validated, authenticated,
fresh snapshot; the caller decides how to display it. Nothing here writes saves.
Use the same monotonic millisecond clock for all calls, including after wake.

The lower certificate ID initiates. Advertisements carry public certificates
and confer no proof of possession. The certificate must pass the pinned owner
CA check, and the handshake must establish mutual possession and directional
keys before snapshot authentication. Radio addresses only route traffic.
Packets bind sender, recipient, session nonces and sequence. Replays and
revision rollback are rejected. A new handshake uses fresh nonces and keys.
Revision watermarks survive a reconnect while their slot is retained. They are
lost when the bounded slot is reused or the coordinator restarts.

Handshake packets are retransmitted every 750 ms for at most 15 seconds.
One pending slot is reserved per certified ID. A different address presenting
the exact same certificate may replace the pending address after a three-second
lease. Replacement starts a fresh exchange and never extends the original
15-second slot deadline. Once the initiator verifies a responder signature,
the address remains fixed until completion or expiry. Periodic advertisements
let a genuine device recover after a copied certificate was advertised from a
different address. Invalid handshake packets do not cancel a pending exchange
or refresh its deadline. Local crypto failures and expiry may still clear it.

The responder caches the final acknowledgment for retransmission. An active
session expires after five seconds without a fresh authenticated snapshot;
publish more frequently than that. Malformed packets and unauthenticated
advertisements do not extend the lifetime. Sequence exhaustion closes the
session. The caller must continue broadcasting and publishing to reconnect.

Public certificates can be copied. An attacker can therefore occupy one
bounded pending slot per copied identity or cause radio/verification work
without completing a handshake. Unknown advertisements are rate limited, and
pending slots expire. Repeated spoofed addresses can still disrupt a handshake.
This policy does not guarantee availability against radio denial of service. Real radio
channel selection, peer registration, callbacks, scheduling, congestion,
power-loss behavior and physical acceptance remain integration work.
