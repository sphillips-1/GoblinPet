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

## Epic 1.4: GVC3 combat and recovery

The same `chief1` key grows to 72 bytes (still below the 91-byte verified
write buffer). Little-endian GVC3/version 3 retains bytes 6–43 of GVC2
including previous practice, mentoring, durations and UTC anchor. Activity
values 3 duel, 4 warleading, 5 duel recovery, 6 war recovery extend the
unchanged 0–2 values. New fields:

| Offset | Size | Meaning |
| --- | --- | --- |
| 44 | 8 | Lifetime duel quarter-practice credits |
| 52 | 8 | Lifetime warleading quarter-practice credits (chief and every present stable follower) |
| 60 | 2 | Frozen player base power |
| 62 | 2 | Frozen enemy power |
| 64 | 1 | Difficulty 1–3 skulls |
| 65 | 1 | Frozen player die 1–6 |
| 66 | 1 | Last result: 0 none, 1 duel won, 2 duel lost, 3 war won, 4 war lost |
| 67 | 1 | Reserved zero |
| 68 | 4 | CRC-32 |

GVC1/GVC2 decode and verified, atomic replacement preserve all original
fields; newly added fields initialize zero. Read errors, unsupported
versions, CRC/seat/archive mismatch, impossible timer/combat/result shape,
nonzero war credits or group activity without present followers, and
progressed Prepared activation block without reinitializing. Prepared
requires pristine activity and all four credit counts zero. No GVS3,
activation journal, legacy bank, care, friendship, danger or provisioning
changes. Never downgrade to firmware unable to decode GVC3.

Start saves exactly one player roll and strength snapshot along with the
duration before publishing activity. No cancel after battle starts. Timer
completion compares frozen power+die to fixed enemy power. The same atomic
verified write gives victory or defeat credit and transitions to idle
(victory) or the corresponding recovery phase (defeat). No separate reward
claim. Recovery keeps participants occupied, receives no further reward
and clears the activity/snapshot upon elapsed completion. A trusted elapsed
interval can span both phases; delayed UTC reconciliation subtracts current
boot monotonic time once. If time is unavailable, retain the bounded
checkpoint interval; no invented offline progress. The last result
persists until a new activity starts, including when boot crosses both
phases. No automatic repeat or permanent losses.

A quarter credit is intentionally smaller than a completed training
session. Every present stable follower receives identical mentoring and
warleading history while membership is immutable. Future roster changes
must expand **both** counters into individual slot-bound state before any
recruitment or splitting. No old scout gains inferred experience, and a
missing or unrescued slot receives none. All durable counters saturate
rather than wrap. No actual NVS or physical device tests occur in public CI.

## Epic 1.5: visual milestones — no format change

GVC3 remains exactly 72 bytes with existing key, counters, activity, timer,
anchor, frozen combat and CRC. The renderer derives cosmetic tier from
verified `leaderPractice()` on each frame; no equipment key, migration,
new write or separate claim. Legacy mode and blocked saves do not receive
earned equipment. A crash after a durable award still recovers the exact
new cosmetic tier on reopening, and a canceled/incomplete activity
cannot grant a tier. Final cosmetics never cap stored progression. The
existing no-downgrade, archive/seat binding and activity-tolerant OTA
contract remain unchanged.
# Epic 2.1 — Inner Circle record

The `chief1` key remains the single atomic activity and progression record in
each existing device namespace. GVC4 is 80 bytes. Its first 68 bytes retain
the GVC3 fields with the new magic and version. Bytes 68–71 hold the four
leader archetypes in position order, 72–74 hold zero-based stable follower
catalog slots for the three lieutenant positions, and byte 75 is reserved
zero. The final four bytes hold the existing CRC. Archetype IDs are 0 for
unchosen, 1 Melee, 2 Ranged, 3 Stealth and 4 Magic. A vacant position has
slot 255 and an unchosen role. Position zero always refers to the existing
Chieftain. Each appointed leader has a distinct role and a distinct present
follower slot.

GVC1, GVC2 and GVC3 are decoded with their original lengths and checksums.
The upgrade retains all earned counters, activity, remaining time, trusted
clock anchor, frozen combat outcome and recovery state. It initializes the
new choices as unchosen and the positions as vacant. A verified atomic write
replaces the old record; interruption leaves either the old or new record
readable. The immutable archive, activation journal, original banks and
provisioning remain unchanged. Unknown versions, corrupt values, incorrect
seat/archive bindings or invalid assignments block loading without resetting.

Appointments require explicit confirmation while idle and a present,
unassigned stable slot. The owner-approved threshold is 25 whole earned
practice-equivalents from mentoring plus group-combat quarter credits, as
represented by the existing immutable cohort. No legacy class or rescue count
implies eligibility. Role choices and appointments cannot be replaced. Until
individual activities are introduced, the existing group activities still use
the original fixed cohort. Expanding to independent entitlements requires a
later migration that preserves each member's earned credit and in-flight
activity state.

## Epic 2.2: GVC5 individual progression

The `chief1` key becomes a 1,081-byte, little-endian GVC5 record. Its
first 76 bytes carry the GVC4 fields with updated magic and version. The
extension contains 65 fourteen-byte member records, three eighteen-byte
leader work records, four nine-byte participant masks, one legacy-activity
flag and a final CRC-32. A member stores whole practice as a uint64, a
quarter remainder, a permanent role and four matching-session counters.
Matching counters stop at the five-session unlock threshold. Total practice
continues to grow with diminishing returns.

GVC1–4 records upgrade atomically. Each present slot receives the verified
legacy cohort's whole practice and remaining war quarter credits. Existing
lieutenant roles are retained. Ordinary followers receive no inferred
specialization or matching sessions. An in-flight legacy activity retains
its timer, frozen combat result and original participants, including any
appointed leaders who belonged to the old cohort. No new activity can use
those participants until the old activity releases them.

New mentoring snapshots the assigned entourage. Completion writes all
participant credits, matching-session progress and the transition to idle
together. Canceling before the deadline grants nothing. Five completed
matching sessions unlock a role for an ordinary follower, and a separate
confirmation makes it permanent. A confirmed role cannot be changed.
Appointment and redistribution require all activities to be idle.

The game checkpoints active timers at bounded intervals and before sleep
or authenticated OTA. Trusted UTC can recover elapsed time across a restart.
Without trustworthy time, uncheckpointed elapsed time may be lost.
The entire record is verified after each write; failed verification blocks
further writes until reopening the durable record. The larger NVS writes
require physical capacity and wear validation. Older firmware cannot read
GVC5. Do not downgrade after this format is written.

## Epic 2.3: GVC6 leader combat snapshots

GVC6 extends the GVC5 record to 1,108 bytes under the same `chief1` key.
Three nine-byte snapshots hold each lieutenant's combat power, fixed enemy
power, skulls, die and last result. The chief retains the existing prefix.
The checksum covers the entire record. GVC5 records upgrade with empty
lieutenant combat snapshots while preserving all activities and credit.

Combat resolves the role passives and one player die at start. The resulting
power and enemy strength are frozen in the saved snapshot. Reloading never
recalculates or rerolls the fight, including fights started by older versions.
Each leader's timer and participant mask stay bound through recovery. A fight
awards credit once when it ends, and recovery awards no additional credit.
All concurrent changes share the verified record write. Do not downgrade after
GVC6 is written. Physical NVS capacity, write wear and signed OTA continuity
still require acceptance on both devices.

## Epic 3: GVC7 tribal combat

GVC7 extends the GVC6 record on the existing `chief1` key by 20 bytes,
to 1,128 bytes. The extension stores the tribal phase and result, frozen
combined power and enemy strength, skull choice, die, remaining seconds and
UTC anchor. The full record is covered by the checksum. GVC5 and GVC6
upgrade with an empty tribal state while retaining leader activities and
credits. Earlier supported records use the existing migration path.

Recruit counts are derived from saved leader practice. They add no mutable
save slots or independent reward claims. The tribal fight transition updates
all four leaders' credits and existing follower credits in the same verified
write as the result and recovery state. Resting grants no further credit.
Monotonic time is used during a boot, and powered-off time requires a trusted
UTC anchor. A failed write or readback blocks further writes.

Older firmware cannot read GVC7. Preserve the immutable migration archive and
activation journal. Physical NVS capacity, wear, interruption recovery and
signed OTA continuity remain acceptance items on both devices.

## Epic 3: GVC8 recruited leaders

GVC8 extends GVC7 by 42 bytes to 1,170 bytes under the same `chief1` key.
Three 14-byte records preserve the practice, fractional credit, role and
matching-session progress of position-bound recruited leaders. Their IDs
65–67 are outside the legacy catalog. GVC7 upgrades with empty recruited
records while preserving existing leaders, timers, combat snapshots and
credits. Earlier supported versions follow the existing migration path.

An idle tribe may appoint a recruited leader to a vacant position after
25, 50 or 75 whole Chieftain practice-equivalents for positions 1, 2 or 3
respectively. Appointment requires a confirmed Chieftain role and an
unused archetype. The new leader starts with 25 whole practice-equivalents.
Existing legacy appointments remain unchanged. Recruited leader credit and
tribal results share the same verified write. Older firmware cannot read
GVC8, so preserve the archive and avoid downgrades after migration.

## Epic 4 foundation: GVC9 Living World

GVC9 extends the 1,170-byte GVC8 record by 36 bytes under the same `chief1`
key. The extension stores a patrol leader position (255 means none), Readiness
from 0 to 100, a 0–59 second remainder, a zero reserved byte and four unsigned
64-bit patrol-time counters. The existing checksum covers the full record.
GVC5–8 and earlier supported records migrate with an empty Living World state.
Existing leaders, activities, credits and the immutable archive are preserved.
Invalid values, a missing patrol leader or an overlap with that leader's work
fail validation before a write. Older firmware cannot read GVC9.

The foundation defines bounded Readiness and patrol-time operations. One point
per 60 running patrol seconds is an initial tuning value. Runtime patrol
assignment, clock integration, encounters and trophies remain separate Epic 4
tasks. No offline patrol credit is implied by this record.
