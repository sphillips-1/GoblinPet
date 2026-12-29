# Epic 4 — A Living World

Implement the [approved design](tribal-redesign.md#epic-4--a-living-world) for standalone Waveshare Ant and Cat. Epic 3 supplies collective warbands and tribal combat. King, browser Camp and multiplayer remain outside this scope.

## Implementation scope

1. Define versioned Living World state and migration from GVC8, preserving stable slots, existing activities and the `chief1` save key.
2. Add standing patrol assignment, recall and rotation. Any leader can patrol; three other normal activities can run. Tribal battles remain exclusive.
3. Add shared Readiness from 0–100 and permanent patrol progression. Readiness does not decay, helps against hostiles and is consumed only for hostile encounters.
4. Schedule one mandatory pending encounter at a time while the device runs. Persist it across restart, block normal actions until acknowledgment, and restart the timer after resolution. Defer alerts during battle displays. Start with the design's suggested 30–120 minute intervals and 60/40 hostile/friendly weights for tuning.
5. Add beneficial friendly events with welcome scenes and exactly-once rewards.
6. Add hostile interception and camp defense. Healthy idle warbands join, busy ones join after their jobs finish, and recovering ones join if the fight is still active. Existing jobs continue. Only participants earn rewards. Patrol defeat moves the enemy to camp, with no permanent losses.
7. Add permanently unlocked, rare fixed-strength legendary encounters, unique cosmetic camp trophies and victory records. Repeat wins update records without duplicate trophies.
8. Add patrol controls, Readiness shield, records and mandatory alerts. Use existing art for visible reinforcements and scenes. Keep landscape touch controls simple and numerical formulas hidden.
9. Validate migration, timing, power loss, restart, reward replay and simultaneous reinforcement boundaries. Tune balance with simulations and playtesting. Run host coverage and both firmware builds, then track separately authorized signed OTA and hands-on acceptance for each board.

## State and timing contract

GVC9 adds a single patrol position, shared Readiness, a fractional second
remainder and per-position patrol seconds to the existing verified `chief1`
record. A patrol position must refer to an appointed, role-confirmed leader
who has no overlapping normal work. Tribal combat suspends patrol accrual.
The initial rate is one Readiness point per 60 running patrol seconds. At
100, excess fractional credit is discarded. Hostile resolution consumes the
Readiness and remainder in the same durable transition. Friendly events leave
both unchanged. Running-time integration and controls are subsequent tasks.

The encounter milestone will extend the versioned record with a pending event
identity and kind, the running-time delay until the next event, and an active
resolution snapshot. A pending event survives restart indefinitely and blocks
new normal actions. No events are generated while powered off. Defer alerts
until a battle display can safely yield. Reset the delay after resolution.
Persist the selected encounter before presenting it so a reboot cannot reroll.

Hostile resolution records the patrol or camp phase and a four-position
participant mask. Healthy idle warbands join immediately, and busy or recovering
warbands join only after their own activity ends while the defense is active.
The reward uses the final participant mask and commits with the result. Trophy
unlocks and unique awards use stable catalog identifiers and permanent records.
Future record extensions require explicit versioned migration and regression
fixtures. Preserve existing activity timers, archives and device identities.

## Beads trial

The Epic 4 dependency graph is `gp-ji8` in Beads 1.4.1. Run `bd prime` and `bd ready` at session start, `bd show <id>` for acceptance criteria, and `bd update <id> --claim` when taking work. Close only verified tasks. Use `bd dolt pull` before work on another clone and `bd dolt push` to publish changes. Avoid simultaneous writers to one embedded database. Keep `TODO.md` as the milestone index and these design documents as the specification.

The tracker uses embedded Dolt and the Git remote's `refs/dolt/data`. The Git-tracked JSONL export is for review and interchange, not a full backup. Use `bd backup` for full backups. Do not commit database files, credentials or private assets. Preserve existing agent instructions and release gates; no Beads hooks are installed.

The Windows trial verified a fresh-clone bootstrap from the remote, a full backup restored to a scratch database, and dependency unblocking in that scratch copy. Use Beads for the Epic 4 pilot and reassess its value at the milestone handoff. No firmware was built or deployed for this planning change.
