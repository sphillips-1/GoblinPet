# Epic 5 · Rival Tribes

The owner requested starting Rival Tribes while physical single-player acceptance
remains open. Work is tracked under Beads `gp-tnp`. Ant and Cat remain locally
authoritative. King, the browser and the original Guition devices remain outside
this project.

## Foundation

The [snapshot contract](epic-5-snapshot.md) projects the existing four warbands
and camp readiness without changing saves. The projection uses the same
warband calculations as camp. An unactivated tribe or an unchosen chief cannot
participate. The caller supplies an opaque provisioned identity and revision.
The wire checksum detects corruption and cannot authenticate a peer.

[Challenge rules](../firmware/cyd/include/rival_challenge.h) freeze both dice
and powers for a deterministic result. Friendly contests normalize power.
Tribal contests use actual power. Neither mode changes a save or creates lasting
injuries. The interaction layer must retain the frozen result through reconnect.

## Remaining work

The [discovery coordinator](epic-5-discovery.md) manages bounded candidate
slots, retries and authenticated snapshots. A device runtime must service it
over the shared radio and invalidate sessions after network changes.

The [LCD-2 runtime](epic-5-runtime.md) services authenticated read-only
snapshots for activated, provisioned Ant and Cat devices on the same Wi-Fi
channel. It invalidates sessions on radio and maintenance changes. Physical
radio, storage and OTA coexistence acceptance remain open.

The [revision allocator](epic-5-revisions.md) reserves identity-bound blocks
before publishing revisions, preventing rollback after a reboot without writing
NVS for every snapshot.

The [authenticated envelope](epic-5-auth-envelope.md) binds snapshots to a
sender, recipient and session using directional HMAC keys. The
[handshake](epic-5-handshake.md) verifies owner-certified identities and
establishes directional keys through an ESP32 mbedTLS adapter. Radio transport
and session lifetime integration remain open.

The [rally policy](../firmware/cyd/include/rival_rally.h) plans suspension of
all four appointed warbands. It waits for combat, recovery and mandatory
encounters, and captures training and patrol assignments for matching release.
The future save integration must persist the ticket and clock checkpoints
atomically, including the last released ID for safe retries.

The [peer-session policy](epic-5-peer-session.md) bounds provisioned peers and
checks authenticated frames for nonce, sequence and revision continuity. It
requires a separate authenticated transport and provisioning adapter.

The owner selected an offline signing key and separately provisioned device
identities. The [enrollment procedure](epic-5-owner-enrollment.md) installs
owner-signed certificates and a pinned public key over physical USB. Each
device retains its own private identity key. The offline
signing key stays outside firmware, source control and devices. Game trust
remains independent of OTA credentials.

* Verify authenticated discovery and snapshot exchange on physical devices.
* Add live invitations and challenge screens, and connect the rally policy to
  durable local activity suspension and resumption.
* Add co-op encounters with actual strength, normal recovery and exclusive
  legendary trophies. Either tribe can unlock an invitation. Persist rewards
  exactly once and recover safely after disconnection.
* Validate physical Ant/Cat behavior, power interruption and signed release
  continuity with separate authorization. No device release is part of this
  foundation.

The launch design excludes stealing followers, relationship levels and Tribal
Bonds. No multiplayer interaction UI or co-op gameplay is available yet.
