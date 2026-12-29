# Epic 1 — Rise of a Chieftain

Scope: Ant and Cat LCD-2 only. Started 2026-12-28 from verified main
`d64498acb9fb1fafd3c45b92334d7919b4a17566` ([PR #19](https://github.com/sphillips-1/GoblinPet/pull/19)).
Use the [approved tribal design](tribal-redesign.md), not the historical CYD
character progression. Each device retains its already-selected chief.

## Readiness audit

* [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19) is merged and no PRs were open at audit time. Main push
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
* [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19) protects leader pixels during combat and travel; subsequent activity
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

Milestones 1–5 are implemented in source; owner visual approval and physical acceptance remain open.
Milestone 2 introduced the explicit, one-way activation and training screen
on Ant and Cat only. See the milestone 3 baseline below for verified release
evidence; physical migration and UI acceptance remain separate.

## Milestone 1 persistence contract

`chieftain_training.h` depends on the existing migration storage interface.
It verifies the committed migration journal, untouched legacy banks, backups
and exact GVS3 destination using a **read-only** adapter, and binds progress
to the destination checksum and device seat. It refuses non-home archived
phases and requires the caller to establish that danger and other legacy
activities have safely handed off. It never starts or auto-resolves migration.

The original version 1, 40-byte little-endian `chief1` record was the only
key this engine wrote. Milestone 3 upgrades this same key; see below. GVS3 and its journal remain immutable. Fields:
magic GVC1 (4 bytes), version (2), seat (1), activity (1), archive CRC (4),
lifetime personal-practice count (8), duration and remaining seconds (4 each),
trusted UTC anchor (8), CRC-32 (4). Idle has zero duration, remaining and
anchor. Active training has positive duration and remaining, at most duration.
No legacy XP, archetype assignment, names or gold are fabricated. The count
is 64-bit and saturates rather than wraps at its representational limit; no
gameplay level cap. Passive scaling and visible star tiers are not yet defined.

Normal boot never initializes a missing record. A separate, deliberate
first-activation flag allows initialization only against the verified archive;
an existing valid record is reused. The activation journal in milestone 2 proves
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
trust is unavailable. The milestone 2 clock adapter uses the ESP32 64-bit monotonic timer, checks UTC
continuity, and checkpoints at a bounded wear-aware interval and before
entering the bedtime display or accepting authenticated OTA.
This milestone does not claim the physical RTC/NTP or Preferences behavior
has been verified.

Before activation, settle the legacy in-flight journey/battle/return,
danger warning/attack/missing/rescue and nearby activity using legacy play.
Do not silently cancel or reward legacy activities. Do not run legacy mutable
a/b gameplay after committing migration. Preserve archive, Wi-Fi, OTA and
other namespaces. Exact archetype confirmation, balance, and visual equipment
choices remain separate product/acceptance decisions; do not auto-assign them.
No release authorization is implied by this milestone.


## Validation and chat handoff

Local public host checks and coverage gate passed with 96.17% overall measured
C++ lines and 104/104 new training-header lines. Deployment and console
coverage passed their unchanged floors. Both original-placeholder firmware
profiles compiled with PlatformIO 6.1.19 (Ant: 127,316 RAM / 1,225,481 flash;
Cat: 127,316 RAM / 1,228,977 flash, bytes). This verifies synthetic compilation,
not private images or physical performance. See [handoff](handoff.md) for
the audit and remaining checks.

Use separate sequential chats/PRs for milestones 2–5, starting each by
verifying GitHub main and the previous milestone PR. The next chat should
implement only milestone 5 after confirming the preceding PR's status;
carry this document and the handoff forward rather than replaying the chat.
Merging and release still require separate explicit authorization.

## Milestone 2 — live activation boundary and personal training

* Start on verified main `44069026dfe387ca1be1eacb0889df431e7c707e` ([PR #20](https://github.com/sphillips-1/GoblinPet/pull/20)).
  Prior public [checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52439255542)
  and [synthetic compile](https://github.com/sphillips-1/GoblinPet/actions/runs/52439255583)
  passed; [main build 52440344323](https://github.com/sphillips-1/GoblinPet/actions/runs/52440344323)
  compiled both private images, skipping approval and deployments.
* Before activation, the legacy game continues normally. **Chief** is offered
  at Home only after actionable danger and nearby/merchant activity have
  finished. The preview explains that old dungeon/shop play pauses; **Begin**
  deliberately commits the migration. Back leaves all saves unchanged.
  A new install establishes the original seat's pristine legacy record first.
  A dormant initial warning with no scouts is not an actionable event.
* The verified `chief-act1` Prepared/Active journal precedes migration writes
  and binds seat, GVS3 destination CRC and exact danger bytes/presence.
  The raw NVS adapter uses the same tribe namespace, checks types, errors,
  lengths and commit results. Recovery resumes Prepared writes idempotently;
  Active boot never recreates a missing chief. No legacy bank, archived
  danger, old gold, scout class/missing bit, badges, care/friendship key or
  provisioning key is altered by activation. After activation the legacy
  mutable dungeon/shop/danger/nearby controllers are disabled. Existing
  roster and idle camp care remain; new group/combat activities are later
  milestones. This is a one-way handoff; do not flash earlier gameplay.
* The landscape screen preserves Pipmere/Iriwick's existing art and name.
  One large Train button begins a provisional five-minute session, Cancel
  ends incomplete practice without reward, Back returns to camp without
  canceling. While training the chief is away, no other chief activity or
  care runs, and the camp button reads Training...; reopening shows a
  countdown and progress bar. Completion automatically persists one practice
  credit; power/stars/passive scaling are milestone 3, not fabricated here.
* ESP32 monotonic microseconds supply elapsed time, independent of display
  dimming and bedtime. UTC is usable only after an SNTP callback and two
  seconds of continuity; corrections/backward time invalidate the anchor.
  Boot waits at most 15 seconds for trust; if unavailable, only current
  boot elapsed is credited and unprovable powered-off time is discarded.
  Checkpoints persist every 15 seconds, at clock-trust changes, completion,
  cancellation, and bedtime display transitions. A sudden loss with no
  trusted UTC can lose up to one checkpoint interval of elapsed practice.
  Display sleep is not deep sleep. There is no automatic repeat or negative
  consequence for time offline.
* Signed maintenance reports busy phase 4 during training, activation recovery
  or nearby occupancy. The revised activity-tolerant preflight accepts healthy
  gameplay; authenticated OTA first checkpoints active training. Identity,
  secret storage and signed status remain available; incomplete activation or
  storage errors still refuse updates. See [deployment](deployment.md).

Pre-release acceptance remains mandatory: physical touch/progress and existing
art for both devices, backup review, NVS storage capacity and actual power
loss at each journal step, offline/SNTP continuity and reboot, signed active-gameplay
preflight, and no downgrade. This PR is not deployment authorization.

## Milestone 3 — mentoring and permanent growth

Baseline: verified main `40de02fcd7ec7ef40907f6d1952ca24868db5bb6`
([PR #24](https://github.com/sphillips-1/GoblinPet/pull/24), merged).
[Main build 52557343166](https://github.com/sphillips-1/GoblinPet/actions/runs/52557343166)
built both private images, skipping approval/OTA. The preceding approved
[release 52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955)
for `392c953` ([PR #23](https://github.com/sphillips-1/GoblinPet/pull/23))
passed both authenticated uploads and signed post-reboot checks. The newer
durable recovery code is in main, not verified installed by this evidence.

* **Train** remains personal practice (initial five minutes); **Mentor**
  trains with every currently present follower (initial ten minutes).
  The choice is one tap and only available for an activated tribe with
  at least one present follower. No follower selection, invented recruits,
  archetype assignment, permanent equipment, duels or warleading.
* The chief can occupy only one activity. Solo practice occupies the chief;
  mentoring also occupies the present cohort, which is absent from the
  idle camp while training. Missing and unrescued slots never participate.
  Other independent leader/warband activities are not introduced yet.
  Back keeps training; Cancel forfeits an incomplete session. Completion
  wins at the deadline and never requires a separate claim.
* The GVC2 record retains the original personal-practice count and adds a
  separate completed-mentoring count. Either kind advances the chief; each
  present follower earns one permanent mentoring credit per completed group
  session. Since the verified archive is immutable and membership identical
  throughout this milestone, the cohort counter represents each eligible
  stable slot exactly, with no extra roster writes. See [save migration](save-migration.md)
  for the version upgrade and future expansion requirement.
* Provisional automatic passive: chief lifetime practice shortens future
  personal and group training, approaching a 20% discount; follower practice
  additionally shortens group training, approaching 15%. Diminishing marginal
  benefit follows `count/(count+10)`, separate for chief and cohort, combined
  on the base duration and rounded to whole seconds. No points, toggles or new
  combat stats. Duration is fixed when a session starts and never changes
  mid-session, including upgrades/reboots. Both counters saturate only at
  uint64 representation limits; no gameplay level cap. Timer granularity
  eventually limits additional speed gains, not earned practice.
* The chief and follower cohort have separate five-star displays in
  bronze/silver/gold/platinum/legendary colors, balanced by square-number
  milestones (1, 4, 9, 16...). A bar tracks progress to the next milestone.
  Beyond the final visual tier (25 milestones), stars stay legendary and
  the bar continues to the next hidden milestone. No raw practice values
  or stat numbers are exposed. Population and remaining time are allowed.
* The two activity types use the same established monotonic/UTC timer,
  checkpoint interval, delayed-time reconciliation and atomic reward+idle
  transaction. Both report phase 4 while busy; healthy authenticated OTA
  checkpoints either activity without requiring it to finish. Failed writes
  or unreadable progress block instead of resetting. Existing legacy
  rescue/dungeon and save activity recovery remain unchanged.

Acceptance: verify the next hosted checks and private build independently.
After separately authorized release, test the three-button touch layout
(Train/Mentor/Back), star visibility/color order on both panels, missing
followers, placement of the away camp portrait/roster, completion/cancel and
power-loss/OTA mid-mentoring. Actual NVS, timing and artwork are not covered
by synthetic compilation. Preserve the activation and downgrade boundary.

## Milestone 4 — duel and warleading

Baseline: verified main `a7b8b0d00a76059c2351d37dadfe156904b901f3`
([PR #25](https://github.com/sphillips-1/GoblinPet/pull/25), merged).
Its [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52560837023)
and [synthetic firmware compile](https://github.com/sphillips-1/GoblinPet/actions/runs/52560836985)
passed; [main build-only run 52563286909](https://github.com/sphillips-1/GoblinPet/actions/runs/52563286909)
built both private images, skipping release approval and OTA. The last
verified authorized release remains [52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955)
for [PR #23](https://github.com/sphillips-1/GoblinPet/pull/23), with both
device jobs successful. No running-image attestation or physical acceptance.

* Activated Chief menu: **Train / Mentor / Duel / Battle / Back** (group
  choices appear only with a present follower). Duel/Battle opens three
  large tappable one-, two- and three-skull choices (Easy, Hard, Deadly).
  Back from that menu does not start an activity. During battle, Back
  leaves the fight running; no reroll, repeat, battle cancel or recovery
  skip. Cancel remains available for training only.
* Solo chief or chief plus every present stable follower occupies the
  one established activity slot. Missing/unrescued followers never join.
  Group combat and group recovery reserve that same immutable cohort;
  other leader groups, patrol, recruiting and multiplayer remain deferred.
  Camp/bedtime presentation does not show an occupied cohort as idle.
* Provisional balance: fixed solo enemy power 12/17/23 and group power
  18/30/42. Chief base power 10 plus an automatic diminishing bonus
  (approaches 12) from all earned practice-equivalents; for group combat
  add a diminishing present-cohort size bonus (20n/(n+8)) and a cohort
  growth bonus (approaches 12). Each fight rolls one player-side d6 once,
  comparing player power plus die with the fixed enemy score; ties win.
  No enemy dice, player stat allocation or new archetype assignment.
  Player and enemy power, skulls and die are frozen before animation.
  Fight duration 60/90 seconds (solo/group) times skull count. Defeat
  grants small permanent growth and 120/180 seconds of non-skippable
  recovery; no changes to identities, roster, earned stars, care or saves
  outside the existing chief record.
* Victories earn 4/8/12 quarter-practice credits; defeat earns one.
  Chief derives progression from personal, mentoring and both combat
  counters, followers from mentoring and group combat only. Fractional
  credits accumulate forever; whole practice-equivalents drive existing
  star milestones and the training-speed passive, plus the new combat
  power passive. No raw stat/XP numbers in the UI. Balance is provisional,
  not new owner preferences. Roster mutation must expand both historical
  cohort counters before altering membership.
* Same native 320×240 scanline renderer as the host preview. Existing
  free-moving role-aware scout swarm (up to 24 representative sprites),
  existing cached chief sprite foreground and seat-specific projectile/
  swing cues, original compact pixel foes, golden leader marker (not
  equipment), skulls, one visible die, two aggregate health bars and a
  timer. Bars visually interpolate toward the durable outcome; animation
  has no independent damage or gameplay RNG. On defeat the chief view
  displays retreat/rest countdown; on resolution the persisted result
  is visible on the Chief screen until the next activity. No numbers
  floating over sprites, no grid or log.
* GVC3 atomically upgrades GVC1/GVC2, preserving existing timers and
  credits. Victory or defeat credit is committed with idle or recovery;
  recovery expires without another reward, including trusted elapsed time
  spanning both phases. OTA still reports phase 4 and checkpoints the
  entire active record without gameplay-only exclusion. See
  [save migration](save-migration.md) and [deployment](deployment.md).

Public preview regression: run `g++ -std=c++17 -I firmware/cyd/include tests/chieftain_combat_scene_test.cpp -o /tmp/chief-preview`;
run `mkdir -p /tmp/chief-preview-frames && /tmp/chief-preview /tmp/chief-preview-frames`
to generate 12 320×240 PPM frames (three moments for both seats and modes).
Original geometric fixture sprites are **not** the actual licensed character
art; firmware uses the actual existing cache. Preview images are generated
outside Git. The host test protects row bounds, chief silhouette, marker,
two health bars and changing animation frames.

Before an authorized release, review hosted checks and private build
separately. Physical acceptance on both LCDs still needs five-option
layout/touch (including skull cards and Back), art, contrast and smoothness,
victory/defeat and recovery, full/missing/empty cohort occupancy, real
NVS upgrade and power interruption, delayed clock trust and approved OTA in
both battle and recovery. No downgrade after GVC3; no merge or release
authorized by implementation. Next: milestone 5 visual milestones and acceptance (below).

## Milestone 5 — visual milestones and acceptance

Verified main `7d3ef4a223ba09af84f1ed50ecfbd8649d8ca7c5` after
[PR #26](https://github.com/sphillips-1/GoblinPet/pull/26), merged.
[Host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52567605566)
and [synthetic compile](https://github.com/sphillips-1/GoblinPet/actions/runs/52567605588)
passed; main [private build 52568355283](https://github.com/sphillips-1/GoblinPet/actions/runs/52568355283)
built both devices, skipping approval and OTA. No dispatch release for
this main SHA was found; last verified signed release remains
[52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955).
No running-image attestation or physical acceptance implied.

### Automatic equipment

Cosmetic gear is derived on demand from `State::leaderPractice()` (all
four earned activity counters, including accumulated combat quarter-credit),
never a separate save, inventory, purchased item or active ability.
Provisional thresholds for visual review:

| Whole earned practice-equivalents | Cosmetic milestone |
| ---: | --- |
| 0 | Original camp gear and identity |
| 1 | Bronze clasp |
| 4 | Iron shoulder armor |
| 9 | Silver headpiece/crown with blue jewel |
| 25+ | Gold regalia with gold armor, clasp and crown |

Thresholds are deliberately independent of the existing five colored star
tiers (legendary starts at 625 practice-equivalents). No change to training
speed, combat power, rewards, cohort growth, timer durations, or permanent
progression. Earned progression can continue after the final cosmetic and
star tiers, with unchanged diminishing returns and representational limits.
There is no manual equipment selection, claim, reroll, or new archetype.
Existing Pipmere and Iriwick sprite sheets, coloring, weapons and names
remain the source of identity. The original modular pixel accents sit on
the opaque torso and above the current frame's head; no replacement sprite
or private art is checked in. Cat uses its established torso anchor.

The same native sprite compositor is used in idle camp (including care
rotation), the animated Chief panel for idle, personal training, mentoring
and recovery, and active solo/group combat. The chief stays foreground in
combat after scout/foe/strike layers. Occupied chiefs remain absent from
camp; the existing away label and cohort exclusion still apply. Bedtime
sleeper remains the original resting sprite. The activated Chief panel
uses a shared scanline renderer and touch rectangles, a 72×34 Back at
upper left, and up to four 152×40 controls. During practice the large Cancel
is available and Back continues activity; combat and recovery have no
Cancel. Separate five-star bars, current equipment label, countdown,
and outcome/automatic growth message preserve child-friendly feedback.
No changes to the legacy activation confirmation or skull-choice flow.

### Integration audit and owner approval

| Area | Verified in host/source | Still needs physical acceptance |
| --- | --- | --- |
| Save activation / identity | Existing journal, migration, wrong-seat, old-version, interrupted-write and immutable archive tests; no save format change | Both seats, NVS free space, interruption and backup/identity review |
| Training and mentoring | Cancel/no credit, exclusive occupancy, safe missing/full/empty cohorts, timer checkpoints, delayed clock and automatic rewards; milestone crossings from earned practice | Real touch, sleep/clock, unplug/reboot, retained participant state |
| Duel / warleading | Fixed opponent and saved player die; atomic victory/defeat, non-skippable recovery, repeated reopen, exact cohort credit and foreground checks | Actual LCD animation, full crowd readability and recovery |
| Equipment | 0/1/4/9/25 thresholds, all activity credit sources, interrupted final-tier award, no extra writes, further growth; native raster bounds, fixture face/silhouette preservation and touch layout fixtures | Approved private-art fit for every animation pose / LCD color and contrast |
| OTA | Existing signed phase-agnostic checkpoint, activity recovery and independent release tests, workflow unchanged | Explicitly authorized signed OTA while busy on both devices; verify actual saved timers, existing identity and artwork |

Public native preview command (no hardware or private inputs):

```sh
mkdir -p /tmp/chief-preview-frames
g++ -std=c++17 -I firmware/cyd/include tests/chieftain_combat_scene_test.cpp -o /tmp/chief-preview
/tmp/chief-preview /tmp/chief-preview-frames
```

32 full 320×240 fixture frames: per seat five equipment tiers plus training,
mentoring and recovery; camp day/night; and three moments each for duel
and group combat. The shared Chief and combat surfaces are the actual
firmware renderer, and camp uses the actual landscape, scout, sprite and
footer compositors with original geometric fixture tiles (not the full
hardware-dependent care/SD pipeline). All input character/tile art is
synthetic in public scratch. Actual private cache sprites, color order,
touch, timing and performance still require private runner/device review.
Do not mistake synthetic previews for approval of production art. Images
remain outside Git.

No physical tests, private build of this new branch, merge or release
authorized. Keep Epic 2 and multiplayer deferred. Review owner previews,
hosted PR checks and the private build separately before any approved
release. The success of source and synthetic compilation is not Epic 1
physical acceptance.
