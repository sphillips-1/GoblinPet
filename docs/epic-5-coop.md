# Cooperative legendary encounters

The [cooperative journal](../firmware/cyd/include/rival_coop.h) stores one
locally authoritative encounter. An activated tribe can originate an invitation
for a legend it has unlocked. The receiving tribe can accept even if it has
not unlocked that legend. Either device can be the originator. The selected
catalog enemy ID stays stable across saves and protocol versions.

The authenticated live session supplies the peer identity and verifies the
originator's unlock claim. The recipient must explicitly consent before
allocating its own durable serial. Each side freezes the actual power of all
four warbands and its own die. Persist each preparation before sending the
corresponding invitation or acceptance. The originator persists the accepted
peer values with `bind` before sending Commit. Commit and Ack retries use
the same two serials and frozen values. A matching `commit` never restarts
the timer. A bound preparation cannot be casually cancelled while a Commit
may be in flight. Persist an authenticated rejection before clearing it.
Confirm and ConfirmAck establish that both devices durably committed. A
completed journal remains locked until acknowledged. Lost final replies need
an idempotent response even after the responder has cleared its journal.

Each device resolves the same fixed catalog enemy against the sum of the
two frozen powers and dice. On victory each tribe receives eight quarters of
practice per warband and the same catalog trophy, including when only the
other tribe had unlocked the encounter. A repeated victory increments the
existing legend record and preserves its unique trophy. On defeat each tribe
receives one quarter and enters 180 seconds of normal group recovery.
The local journal transition, practice and legend record must be written in
one verified save transaction. Only the first transition returns an award.
Failed writes discard the entire candidate state.

The journal's 48-byte little-endian extension is protected by the enclosing
save checksum. Its monotonically increasing local serial survives clearing
and reboot. Exhaustion fails closed. Prepared, fighting and recovering states
block ordinary activities. The live session must reconcile interrupted
handshakes using the saved serials and must retain completed state until
uncertainty about delivery is resolved. The rally ticket separately retains
paused training and patrol assignments. No remote device can write a local
save or claim a reward directly.
