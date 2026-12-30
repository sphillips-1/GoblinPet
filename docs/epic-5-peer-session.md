# Epic 5 peer session policy

`rival_session::Table<Capacity>` holds explicitly provisioned peer identities and
their transient session state in bounded memory. Choose capacity at build time.
Provisioning never evicts an existing peer. Only trusted provisioning code may
call `provision` or `revoke`. The table does not discover, authenticate or store
devices, and has no access to gameplay saves.

## Transport boundary

The adapter must authenticate the complete message, including its payload,
header fields, sender and intended recipient, and bind the verified key to the
provisioned identity before calling `accept`. Pass zero for an unverified
sender. A Wi-Fi MAC address, CRC, device name or unauthenticated discovery
announcement is insufficient. Discovery and provisioning must be implemented
and reviewed separately. Do not send credentials or raw saves in snapshots.

Call `begin(id, freshLocalNonce, nowMs)` for each connection attempt. Generate
the nonzero nonce with a cryptographically secure random source and never
reuse it, including across reboot. A signed hello carries `echoNonce=0` and a
nonzero sender nonce. `Hello` permits sending a signed echo of the sender
nonce; it does not establish a session or refresh the timer. A signed frame
echoing the local nonce establishes the session. Retransmit the echo as needed
when a hello from the established sender is received. The adapter must validate
the snapshot format and bounds before acting on an accepted frame.

Within a session, the sender nonce is fixed and sequence numbers must strictly
increase. A revision may repeat for heartbeats but must not decrease, including
after reconnect. The in-memory revision watermark does not survive reboot or
revocation. Revision and sequence must not wrap. On timeout, close and begin
with a fresh nonce. Poll `expire(nowMs)` regularly, including after waking,
before reading nonce accessors. Unsigned millisecond subtraction handles a
single clock rollover when polled regularly. The caller owns reconnect policy
and durable, idempotent gameplay transactions.

This policy alone does not implement a secure radio channel or prove physical
discovery, key provisioning, snapshot exchange or multiplayer gameplay.
