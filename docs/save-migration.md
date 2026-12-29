# Epic 0 save migration contract

## Durable activity recovery

The durable activity recovery milestone left the activation journal, GVS3 archive and original `chief1` unchanged on disk. Epic 1.3 upgrades only `chief1` as described below.
`ota-time1` now also checkpoints legacy timed phases every 30 seconds and on
binding changes. Its version 2 record binds the seat, save revision and digest,
game and danger phases and danger digest. Version 1 checkpoints remain readable
without an offline-time anchor. No legacy roster, danger or reward is rewritten
by a timer checkpoint. A mismatched binding is stale and is never applied.

After reboot, a matching checkpoint restores elapsed time. Once SNTP time has
passed the continuity check, the device can credit time since the checkpoint,
subtracting elapsed time already counted this boot. Missing or backward time
earns no offline credit. A crash before the next checkpoint can lose up to
30 seconds without trusted time. The existing rescue deadline still applies.
Training uses the same delayed-trust principle and atomically writes its
completion credit with the transition to idle. Legacy dungeon rewards and
phase transitions remain in the same alternating save record.

Authenticated OTA forces a checkpoint before app transfer regardless of healthy
activity. Storage errors still block transfer. Do not downgrade to firmware
that cannot read version 2 of `ota-time1`. Future new activities should use
their own stable activity IDs, durable phase/reward transactions and versioned
records bound to the immutable archive. The legacy revision/digest binding is
not a general-purpose ID for new activities.

The host-testable migration contract in `firmware/cyd/include/save_migration.h` is now consumed by the Epic 1.2 activation controller. No device has been migrated in development. Release requires owner authorization and physical power-loss validation.

## Legacy evidence

The active local camp uses 80-byte `tribe::Save` records in keys `a` and `b` in the device-specific `tribe-ant` or `tribe-cat` namespace. The format byte is 1 or 2, the catalog byte is 1, and the FNV-1a checksum covers the first 76 bytes. The 65 slot bytes retain class IDs and the missing bit. A zero slot is unrescued. The leader byte identifies the device seat. There are no legacy per-goblin levels or experience values.

The newest valid bank wins using wrapping 32-bit revision ordering. Identical revisions with different bytes and half-range revision differences are ambiguous and stop migration. A corrupt or truncated bank can fall back to the other valid bank. A future format/catalog or a valid wrong-seat record stops migration even if the other bank is valid. Oversized reads and storage failures stop without proceeding. Two absent banks return `NoLegacy`; the Epic 1.2 controller handles fresh-install initialization only if no activation or existing gameplay keys indicate prior state.

## Envelope and owner decisions

All multibyte fields are little-endian. The `GVS3` envelope has a 16-byte header, a 71-byte payload and a four-byte CRC-32/ISO-HDLC over the header and payload. The header contains magic, 16-bit save version 3, 16-bit content version 1, legacy revision, payload length and zero reserved flags. The payload contains seat, legacy phase, target slot, legacy save format, two zero reserved bytes and all 65 original slot bytes. Protocol versioning remains separate. Slot indices and catalog IDs keep their existing meanings.

The owner chose to discard legacy gold after recording migration provenance. The new envelope has no spendable balance. The journal binds the original backup checksums to the new envelope checksum, and the envelope retains the source revision and format. The original banks and byte-for-byte rollback backups still contain historical gold. This is not a secure erasure operation.

The owner chose to preserve the current chief and require new progression for future eligibility. No legacy level or eligibility is inferred for ordinary scouts. The existing chief is the initial Chieftain; archetype confirmation and new progression fields belong to the later gameplay release. Legacy phase and target are retained as evidence. The eventual release must explicitly resolve an in-flight journey, battle, return or danger/rescue event before enabling play. This prototype does not award rewards, resume or cancel an activity, or modify danger, care, friendship, art, Wi-Fi or OTA settings.

## Journal and recovery

The storage interface requires durable atomic replacement of each individual key. A platform adapter must distinguish missing keys from read errors and reject oversized values. The implementation writes only `mig-a`, `mig-b`, `mig-j` and `tribe3` in the existing tribe namespace. It never writes or deletes `a` or `b`.

1. Capture both legacy banks, including presence and exact partial bytes, into separately checksummed `GVBA` backups. Read back each write. Existing backups must match the source exactly.
2. Write and verify the `GVMJ` prepared journal, binding both backups and the deterministic destination.
3. Write and verify `tribe3`, then write and verify the committed journal. Only a committed journal with matching backups and destination is considered migrated.
4. On reboot, repeat the operation. Matching completed writes are reused. Unexpected destination data, damaged journals, changed legacy banks or conflicting backups fail closed. No partial destination is published.

An explicit rollback marks the journal rolled back after verifying the source and backups. It leaves both legacy banks, backups and any destination intact. Repeated rollback or migration after rollback returns `RolledBack`. A later release must define deliberate reactivation and migration of post-activation saves before permitting rollback after gameplay. The current contract rejects changed destination bytes. Never automatically downgrade a newer save.

## Validation and release boundary

`tests/save_migration_test.cpp` covers empty and full rosters, missing and absent slots, legacy phase preservation, corrupt and future records, revision wrap and ambiguity, power loss after each durable write, failed writes, repeated migration, rollback, and untouched unrelated keys. Simulated power loss assumes atomic per-key writes. Hardware testing must verify NVS behavior, capacity and write failures on both devices. The host test is included in the public coverage gate. No live device access or firmware integration is authorized by this design.

## Epic 1 live consumer

The [personal training core](epic-1-chieftain.md) verifies committed provenance
read-only and writes only the separately versioned `chief1` record. On a
safe legacy Home screen the player can choose Chief > Begin; no migration
runs merely by installing firmware. Legacy journey, battle, return, danger
warning (with scouts), attack, missing/rescue, nearby and open merchant
activities must settle through legacy UI first. The fresh-install dormant
warning is allowed when the tribe consists only of its chief.

`chief-act1` is a 20-byte, little-endian GVA1 record: magic (4), version (1),
state (1: Prepared, 2: Active), seat (1), danger-present (1), GVS3 CRC (4),
danger bytes CRC (4), record CRC (4). The prepared record is written and
read back before any backups/migration writes. The source banks are selected
with the same strict rules as migration. The danger record is verified
against the original roster, and its exact bytes and presence are bound to
the activation marker. Only while Prepared may a missing chief record be
initialized; if present it must be valid, idle and pristine. After GVS3
commit and verified chief creation, write/read back Active. No player action
can run until Active is verified. An interruption at any individual write
reuses earlier verified writes. Active startup verifies migration and
requires the existing chief record; it never reinitializes it. Orphaned
migration keys, unexpected marker, future/invalid source, wrong seat or
storage error block progress. Do not erase keys to recover.

The current code never rewrites a/b or danger1 after the marker exists.
Legacy values including gold remain in original banks and verified backups,
not spendable in the new camp. Other save keys (friendship, care, badges)
are retained; idle care and friendship may continue without touching the
archived banks. No Wi-Fi or OTA namespace changes. Prior firmware is not
aware of this marker, so **do not downgrade** after activation, including
by reverting this feature on main. No automatic rollback/restore is
implemented after activation; require a separately reviewed migration-aware
recovery. Old mutable dungeon/shop/danger/nearby gameplay is intentionally
unavailable until its replacement is implemented, and this is disclosed
on the activation screen.

The host fixtures exercise every activation write interruption and failure,
both seats/fresh installs, legacy events, lost slots, corruption and
wrong-seat/missing-progress refusal, timer discontinuity and occupancy.
They do not simulate actual ESP32 NVS power loss, clock hardware or touch.
Require physical, authorized verification before activating children's saves.

## Epic 1.3: GVC2 mentoring record

The same `chief1` key grows from 40 to 48 bytes. The v2 little-endian
record (magic GVC2, version 2) keeps seat at byte 6, activity at 7
(0 idle, 1 personal training, 2 mentoring), archive CRC at 8, lifetime
personal count at 12 (u64), duration at 20 and remainder at 24 (u32 each),
UTC anchor at 28 (u64), and adds completed mentoring count at 36 (u64).
CRC-32 moves to byte 44. No changes to legacy keys, GVS3, `chief-act1`, or
`ota-time1`. Prepared activation still requires an absent or pristine idle
record, including zero mentoring credit.

Read and validate both versions, reject unknown version/length/CRC/seat/origin
and invalid timer shapes. A valid GVC1 is atomically replaced and read back
as GVC2 on open, preserving in-flight personal duration, remaining, UTC
anchor and accumulated practice verbatim; mentoring begins at zero. On
interruption before/after the replacement, reopen either valid version.
Already-Active missing records still fail closed. Old firmware cannot read
GVC2; do not downgrade after the new record is written.

Every present stable follower slot in the exact immutable archive earns
the shared mentoring count; absent, missing and out-of-range slots earn
zero. One cohort count is deliberately sufficient because membership cannot
change after activation in this milestone. A mentoring activity or nonzero
mentoring count with no present follower is rejected. Future recruitment,
individual specialization, or splitting cohorts **must first migrate this
count into each eligible existing follower's durable progression** before
changing roster membership. Do not grant historic mentoring awards to new
recruits. Chief lifetime growth is the saturating sum of the two counters.
One verified atomic record awards the chief and all participants and changes
activity to idle; no partial group claims or replay. A cancel before expiry
awards nothing and releases all occupancy. No catch-up sessions.
