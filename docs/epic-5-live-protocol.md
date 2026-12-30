# Live Rival negotiation

LCD-2 devices exchange live messages inside an established, mutually
authenticated Rival session. The envelope binds both certified device IDs,
session nonces, a shared snapshot/event sequence and the sender's snapshot
revision with directional HMAC-SHA256. Messages are authenticated and
visible on the radio. Transport retries use fresh sequence numbers.
The game loop checks the first and second contributions against the latest
authenticated peer snapshot before accepting an invitation or response.

An invitation freezes actual power and a die. The responder explicitly
accepts and freezes its own contribution. Friendly results normalize power
when resolving the contest. Tribal results use actual power. Both use the
same frozen dice. Neither competition changes local rewards or injuries.

Cooperative invitations additionally name a legend and carry the originator's
durable serial. The responder reserves its own serial after consent. Both
devices persist the bound contributions before sending the next phase.
Commit, Ack, Confirm and ConfirmAck are idempotent. A prepared journal resumes
the same exchange after a reboot or timeout. A committed responder retains its
journal until confirmation. A consumed serial can acknowledge a repeated
confirmation after the confirmed journal has been cleared, without changing
the save or granting a reward. This relies on the authenticated initiator
sending Confirm only after receiving the responder's Ack.

The originator's firmware checks its own legend unlock before inviting. The
recipient trusts that assertion from the owner-certified device. This is not
an anti-cheat system for modified firmware. Unavailable peers can leave a
prepared journal pending until they reconnect. Physical radio, power-loss and
OTA acceptance remain open.
