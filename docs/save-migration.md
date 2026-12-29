# Epic 0 save migration contract

The implementation in `firmware/cyd/include/save_migration.h` is a host-testable design. It is deliberately not called by the firmware. No device is migrated by this change. Activation requires a later gameplay release, review of the activity handoff and physical power-loss testing.

## Legacy evidence

The active local camp uses 80-byte `tribe::Save` records in keys `a` and `b` in the device-specific `tribe-ant` or `tribe-cat` namespace. The format byte is 1 or 2, the catalog byte is 1, and the FNV-1a checksum covers the first 76 bytes. The 65 slot bytes retain class IDs and the missing bit. A zero slot is unrescued. The leader byte identifies the device seat. There are no legacy per-goblin levels or experience values.

The newest valid bank wins using wrapping 32-bit revision ordering. Identical revisions with different bytes and half-range revision differences are ambiguous and stop migration. A corrupt or truncated bank can fall back to the other valid bank. A future format/catalog or a valid wrong-seat record stops migration even if the other bank is valid. Oversized reads and storage failures stop without proceeding. Two absent banks return `NoLegacy`; fresh-install initialization is outside this contract.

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

## Epic 1 staged consumer

The [personal training core](epic-1-chieftain.md) checks committed provenance via a read-only migration adapter and writes only a separately versioned `chief1` record. It requires an archived home phase and explicit safe handoff. This adds no live migration, does not update GVS3 or the banks, and must not be used to bypass the activation journal or unresolved legacy activity/danger decisions. Normal startup refuses a missing training record; the first-activation flag is reserved for a future verified activation transaction.

## Milestone 2 activation

`chieftain_activation.h` now coordinates the live handoff using `act3` and
separate `live3-a/b` keys. The original banks and GVS3 remain unchanged after
commit. Preparation requires home and no active danger or rescue. The first
live record retains the roster and clears legacy gold. Normal boots require
valid committed live and training records. See [Epic 1](epic-1-chieftain.md)
for recovery and physical acceptance boundaries.
