# Epic 1 — Rise of a Chieftain

Scope: Ant and Cat LCD-2 only. Started 2026-12-28 from verified main
`d64498acb9fb1fafd3c45b92334d7919b4a17566` (PR #19).
Use the [approved tribal design](tribal-redesign.md), not the historical CYD
character progression. Each device retains its already-selected chief.

## Readiness audit

* PR #19 is merged and no PRs were open at audit time. Main push
  [52418223118](https://github.com/sphillips-1/GoblinPet/actions/runs/52418223118)
  built both private images successfully; approval and device jobs were skipped.
  Manual release [52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339)
  succeeded, including the gate and independent Ant and Cat jobs. Both job logs
  report authenticated upload and signed post-reboot checks. This establishes
  the release route, not running-image SHA attestation or physical acceptance.
* Epic 0's migration contract is host-only. The actual local game still reads
  80-byte a/b records; it has no per-scout levels. Seat 1 uses Pipmere (Ant),
  seat 2 Iriwick (Cat). Preserve the existing seat, chief art/name, all 65
  catalog slots and missing bits. Do not infer levels or spendable new gold.
* Current dungeon progress is rescue/party-based; it has no leader-specific
  experience, training, mentoring or duel. Shop/gold and danger/rescue still
  use legacy gameplay. Journey/battle/return timers use millis since phase
  entry; rescue has a wall-clock deadline. Reboot-safe independent activities
  and reliable clock trust are not yet implemented.
* PR #19 protects leader pixels during combat and travel; subsequent activity
  integration must keep the free-moving swarm and foreground regression.
  Do not change King, browser, legacy networking or OTA provisioning.
* Remaining foundation checks: physical visual/touch/save and power-loss
  acceptance, physical performance baseline, Stealth readability and art
  license evidence, required-check enforcement (main branch metadata reports
  protection disabled; detailed API denied), and live failed-peer retry if
  specifically authorized. This task uses a verified public source snapshot,
  not a saved repository-linked Codex environment. These do not block the
  isolated, inactive core below, but migration activation/release needs the
  applicable acceptance gates.

## Milestones (separate testable changes)

| Milestone | Implementation | Acceptance |
| --- | --- | --- |
| 1. Personal training core | Durable, seat-bound post-migration state, exclusive training, cancel, real-time checkpoint/reboot and exactly-once earned practice. No live activation. | Host fixtures on both seats, storage errors, corrupt/uncommitted archive, clock loss/rollback, interrupted writes, no reset; compile both targets. |
| 2. Safe activation and personal training surface | NVS adapter, migration activation journal including first-record initialization, explicit legacy activity/danger handoff, trusted elapsed-time adapter, safe OTA/idle integration and simple Train/Cancel/Back screen. | Test both legacy saves and fresh installs, in-flight and danger/rescue handling, no dual-write/downgrade, clock/power-loss and touch on physical devices before release. |
| 3. Mentoring and permanent growth | Group training, independent occupancy, leader/follower earned progression, passive diminishing-return benefits, hidden numbers, stars and progress bars. | No overlap, no incomplete reward, relevant automatic benefits, stable existing identities and presentation checks; tune durations/curves without changing saves. |
| 4. Duel and warleading | Solo and group combat with fixed enemy power, player-side stats/dice, passives, recovery without permanent losses, skull choice and aggregate health bars. | Deterministic host outcomes and restart/reward tests, existing leader/boss foreground regressions, chaotic native-screen previews. |
| 5. Visual milestones and acceptance | Finite equipment/headgear visuals, permanent automatic growth beyond final visual tier, child-friendly touch and idle behavior. | Preserve recognized chief appearance and stable catalog IDs; owner-approved previews and authorized physical acceptance for both. |

Milestone 2 implements the activation and training surface below. Milestones
3–5 remain planned. Milestone 1 alone did not activate the firmware path.

## Milestone 1 persistence contract

`chieftain_training.h` depends on the existing migration storage interface.
It verifies the committed migration journal, untouched legacy banks, backups
and exact GVS3 destination using a **read-only** adapter, and binds progress
to the destination checksum and device seat. It refuses non-home archived
phases and requires the caller to establish that danger and other legacy
activities have safely handed off. It never starts or auto-resolves migration.

The separately versioned, 40-byte little-endian `chief1` record is the only
key this engine may write. GVS3 and its journal remain immutable. Fields:
magic GVC1 (4 bytes), version (2), seat (1), activity (1), archive CRC (4),
lifetime personal-practice count (8), duration and remaining seconds (4 each),
trusted UTC anchor (8), CRC-32 (4). Idle has zero duration, remaining and
anchor. Active training has positive duration and remaining, at most duration.
No legacy XP, archetype assignment, names or gold are fabricated. The count
is 64-bit and saturates rather than wraps at its representational limit; no
gameplay level cap. Passive scaling and visible star tiers are not yet defined.

Normal boot never initializes a missing record. A separate, deliberate
first-activation flag allows initialization only against the verified archive;
an existing valid record is reused. The future activation journal must prove
when this flag is safe, including fresh-install handling and power loss
between creation and activation. Missing/corrupt/unknown progressed records
block instead of resetting. All transitions atomically persist and read back
the whole record before updating in-memory state, with practice award and
idle transition in the same write. Any I/O failure blocks further actions
until reopened from durable storage. The single-writer assumption matches
the current local game loop.

Training starts manually only when idle and externally available. The
caller supplies the duration (no balance duration is fixed in this milestone).
Cancellation before the deadline gives no reward; completion wins at or after
the deadline. No repeat or catch-up rewards. Progress is available as a
percentage for a future bar. Clock inputs are explicit: extended monotonic
seconds within a boot, trustworthy UTC seconds or zero if unknown. Checkpoint
uses only monotonic elapsed; boot uses only a positive, trustworthy persisted
and current UTC pair. Missing or backward time never creates offline credit;
unsigned elapsed cannot wrap. Time while powered off may be uncredited when
trust is unavailable. The clock adapter must validate continuity, extend
millis wrap, checkpoint at a bounded wear-aware interval and before orderly
sleep/OTA, and distinguish clock correction from genuine elapsed time.
This milestone does not claim the physical RTC/NTP or Preferences behavior
has been verified.

Before activation, explicitly settle the legacy in-flight journey/battle/return,
danger warning/attack/missing/rescue and saved OTA preflight semantics.
Do not silently cancel or reward legacy activities. Do not run legacy mutable
a/b gameplay after committing migration. Preserve archive, Wi-Fi, OTA and
other namespaces. Exact archetype confirmation, balance, and visual equipment
choices remain separate product/acceptance decisions; do not auto-assign them.
No release authorization is implied by this milestone.


## Validation and chat handoff

## Milestone 2 activation and personal training

The LCD-2 firmware opens the existing device namespace and preserves the
selected chief and all catalog slots. Fresh installs first create the ordinary
legacy home record. Existing journeys, battles, returns, attacks, missing scouts
and rescues finish through their existing paths. A quiet or warning home state
can then activate. The warning is preserved. The activation journal `act3`
records preparation and commitment against the original selected bank. The
existing migration journal and backups remain immutable. `live3-a/b` hold
checksummed, seat-validated gameplay records bound to the archive. `chief1`
is initialized only during preparation. Interrupted preparation resumes; missing,
corrupt or conflicting committed data blocks play. Legacy banks are never
written after activation. An older firmware can still write its legacy banks;
the new firmware detects changed provenance and blocks on return. Avoid downgrade.

The NVS adapter checks errors and capacity and commits each key before readback.
Personal training starts manually from Chieftain, takes a provisional two minutes,
and can be canceled without credit before completion. Back leaves it running.
Other leader activities are gated while training. Checkpoints occur every 30
seconds and at completion. A 64-bit monotonic clock handles runtime elapsed time.
Only an SNTP callback establishes UTC trust. A delayed first sync credits the
powered-off interval once, subtracting elapsed boot time. Missing or backward
time earns no offline credit. OTA service is suspended during training. The
screen shows a countdown and progress bar. Mentoring, passive bonuses, stars,
archetypes and combat changes remain later milestones.

Host fixtures cover both seats, interrupted activation writes, corrupt records,
live save updates and delayed clock synchronization. Physical NVS power-loss,
clock, touch, display and OTA checks remain pending separately. No release is
authorized by this change.

Local public host checks and coverage gate passed with 96.17% overall measured
C++ lines and 104/104 new training-header lines. Deployment and console
coverage passed their unchanged floors. Both original-placeholder firmware
profiles compiled with PlatformIO 6.1.19 (Ant: 127,316 RAM / 1,225,481 flash;
Cat: 127,316 RAM / 1,228,977 flash, bytes). This verifies synthetic compilation,
not private images or physical performance. See [handoff](handoff.md) for
the audit and remaining checks.

Use separate sequential chats/PRs for milestones 2–5, starting each by
verifying GitHub main and the previous milestone PR. The next chat should
implement only milestone 2 after confirming the preceding PR's status;
carry this document and the handoff forward rather than replaying the chat.
Merging and release still require separate explicit authorization.
