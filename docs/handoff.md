# Session handoff

## Retired care actions

Pet, Berry and Soup are removed from the shared leader menu and touch gestures.
Lift, drop, tilt and automatic sleep remain. Existing care1 records retain their
original IDs and affection. Host regression checks cover retired IDs and reactions.
Release requires the same revision through the King canary and LCD-2 workflow.
Physical touch and display acceptance remains a device check.

## King rescue-only recruitment

King now offers Dungeon from camp when the tribe is idle. Travel to the
captive, choose Free goblin, and return to add one stable-slot follower.
Rescue checkpoints resume after reboot using running time only. Practice
improves leaders and existing followers without creating additional recruits.
Lieutenants require an eligible rescued follower and a confirmed archetype.

GVC13 stores rescue provenance and progress with the training record. The
legacy archive stays immutable. Ant and Cat retain their existing rules.
Host tests cover migration, rescue interruption, failed writes and promotion.
King display, touch and physical rescue completion require hands-on checks.

## King Circle and Tribe layouts

King Circle controls and the Tribe roster now draw on the native 412-pixel
surface with shared drawing and touch rectangles. The roster shows up to three
entries per page with previous and next controls. Host tests cover the control
bounds and roster pagination. Ant and Cat retain their existing layouts and
save formats. Check both screens and roster navigation on the physical King
after release.

## King readiness typography

The King World screen now draws its labels and controls directly on the
412-pixel native surface. The native touch targets share the same rectangles.
This avoids the curved row mapping used by other secondary screens. Ant and
Cat retain their existing layouts and saves. Check readability and each World
button on the physical King after the canary release.

## King World menu crash

USB serial captured a StoreProhibited panic on the deployed King image.
The backtrace resolves to TFT_eSPI::startWrite in drawCirclePanel. Matching
instruction bytes in the deployed image and local diagnostic build confirm
the failing location. KingStage now suppresses physical SPI transaction calls
for its RAM sprite. Shared LCD-2 rendering remains unchanged. Recovery logged
17 ms with over 28 KiB of loop stack available. Physical World navigation
still needs acceptance after the corrected canary release.

## King saved-training startup investigation

The King can show “Opening saved training...” while it waits up to 15 seconds
for a trusted clock before opening the saved training session. A persistent
screen can indicate a hang or reboot during recovery. King-only builds now
provide a 32 KiB Arduino loop stack and log recovery entry, completion or
failure, elapsed time and stack high-water mark over USB serial. Save keys and
formats remain unchanged. Stack exhaustion is a hypothesis pending hardware
logs. No device has been flashed. Verify the King build and collect serial
output if the symptom persists after a canary release.

## King refresh performance

King now coalesces pending drawing, caches calibrated scanline mappings and
transfers larger DMA stripes. Host mapping equivalence tests and benchmarks
cover the optimized path. Physical frame rate and touch response remain open
for a later authorized King canary release. See [King canary](king-canary.md).

## Goblin leveling

The source adds base Orc rescues, four training outcomes and a one-time
16-person roster migration. Active saves retain their immutable archive and
use a versioned slot mask. See [Goblin leveling](goblin-leveling.md) for
the migration and training behavior. Release evidence and physical acceptance
are tracked separately from source checks.

## King native rendering

King composes a 412×412 RGB565 sprite for native camp controls and text.
Shared scenes and the read-only Rowanvale SD artwork retain nearest-neighbor
sampling. The native transform is shared with touch. See
[King canary](king-canary.md) for memory accounting and acceptance checks.
Physical sharpness, refresh timing, PSRAM headroom, touch wake and save
continuity remain subject to hands-on validation.

Multiplayer is hidden behind the default-off `GOBLIN_MULTIPLAYER_ENABLED`
flag. Rival and Nearby entry points are gated. Existing cooperative recovery
and save data are preserved. See [Rival runtime](epic-5-runtime.md).

## King round display

The King game now composes the camp across the round SPD2010 viewport.
Rowanvale remains the leader, and the lower arc holds actions and navigation.
Secondary screens use a circular scanline mapping with shared touch geometry.
The Ant/Cat layout and save paths remain unchanged. Physical display quality,
touch accuracy, idle wake and save continuity still require hands-on checks.
See [King canary releases](king-canary.md) for the release and acceptance path.

King retains the configurable idle backlight timeout and touch wake. Scheduled bedtime and leader naps remain disabled. Physical acceptance remains open in gp-nlp.1.

## Waveshare King canary

The separate King game target uses Rowanvale as leader and the round SPD2010
display driver. King-only release evidence gates Ant/Cat promotion for the
same source revision. Host checks and firmware compilation are recorded in
the source review. The initial King installation, credential setup and
physical acceptance remain open in Beads `gp-nlp.1`. No device was flashed
by this source change. Follow the [King canary runbook](king-canary.md).

## Epic 5 · Read-only Rival snapshots

The LCD-2 runtime now connects owner-certified discovery, mutual authentication
and read-only warband snapshots over the shared ESP-NOW radio. Snapshot
revisions reserve identity-bound blocks in separate NVS storage. Host tests
cover loss, spoofing, replay and revision recovery. Physical radio, power-loss,
memory and OTA acceptance remain open. No gameplay UI or co-op is enabled.
See [runtime](epic-5-runtime.md) and [revision storage](epic-5-revisions.md).

## Epic 5 · Mutual authentication

The handshake binds both certified identities and ephemeral keys, verifies
role-separated signatures and confirms directional keys. The ESP32 adapter
uses mbedTLS and the separately provisioned game identity. Host handshake tests
use mock cryptography. Radio transport, physical validation and live gameplay
remain open. No devices were provisioned or deployed.

## Epic 5 · Owner-certified device identities

Physical USB enrollment creates a separate game identity on each device and
installs an owner-signed certificate and pinned public key. The offline CLI
creates encrypted owner keys and signs explicitly confirmed public identities.
See [owner enrollment](epic-5-owner-enrollment.md). No production key was
generated and no device was contacted. Key rotation and revocation remain open.
Authenticated radio exchange and live gameplay remain separate work.

## Epic 5 · Authenticated envelope

The envelope binds a validated snapshot and session fields to an externally
established directional HMAC key. The focused test passed using a test callback.
Production cryptography, certificate verification and radio integration remain
open. The owner signing key stays offline.

## Epic 5 · Rally policy

The pure rally policy plans suspension and matching release of all four
warbands. It preserves training and patrol intent and waits for combat,
recovery and mandatory encounters. The focused C++ test passed. Save, clock
and UI integration remain open under `gp-tnp.4`.

## Epic 5 · Peer-session policy

The bounded peer table validates session nonces, sequence and revision against
an externally authenticated identity. The focused C++ test passed. Transport
authentication and provisioning remain unimplemented and are tracked under
`gp-tnp.3`. No device deployment was performed.

## Epic 5 · Rival Tribes foundation

The owner requested starting Epic 5. Beads `gp-tnp` tracks the work and remaining
acceptance. The foundation adds a bounded player snapshot, a projection from the
existing warbands and deterministic friendly and tribal challenge rules.
Focused host C++ tests passed. The PR checks and private firmware build remain
separate verification steps. No hardware or OTA was performed.

Peer authentication and transport, live interactions, co-op and physical
acceptance remain open. See [the tracker](epic-5-rival-tribes.md).

## Beads legacy acceptance sync

Open Epic 0–3 work is tracked under `gp-t8q`, `gp-72u`, `gp-d0c` and
`gp-147`. See [TODO](../TODO.md#beads-acceptance-tracking) for the index.
Completed milestones remain historical. No device contact or release was performed.




## Epic 4 integration and acceptance handoff

[PR #41](https://github.com/sphillips-1/GoblinPet/pull/41) merged at
`c4fd0e2870954a3b10ca3b5e8152d41928b3accb`. The
[host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52642614828),
[synthetic builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52642614768)
and [private Ant/Cat build](https://github.com/sphillips-1/GoblinPet/actions/runs/52642981204)
passed. The private build skipped approval and deployment. Both private-art
camp previews were rendered locally. Physical acceptance and a separately
authorized signed release remain open in Beads `gp-ji8.16`. No Epic 4 OTA
or hands-on device validation was performed.

## 2026-12-29 · Epic 4 state foundation

Added the [Living World](epic-4-living-world.md) state contract and GVC9
extension. GVC8 migration preserves active work and the immutable archive.
Host fixtures cover invalid extension data, patrol ownership, bounded Readiness
and migration. All 29 native C++ regressions passed using Zig on Windows.
Both synthetic PlatformIO targets compiled successfully. The runtime patrol
controls and encounter scheduler remain open.

The Windows Python deployment suite cannot import Linux's `fcntl`; the
Linux [PR checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52636561525)
passed for `ed75dc1`, including the coverage gate. The
[synthetic firmware workflow](https://github.com/sphillips-1/GoblinPet/actions/runs/52636561520)
also passed for that revision.
No OTA or physical acceptance was performed.

## 2026-12-29 · Epic 4 planning and Beads pilot

Initialized Beads 1.4.1 and created epic `gp-ji8` with dependency-linked tasks and acceptance criteria. See [Living World scope](epic-4-living-world.md). Verified a fresh clone from the Dolt Git ref, a full backup restore in a scratch repository, and dependency unblocking. The pilot leaves agent hooks untouched and preserves the existing release gates.

Next, define the versioned state and migration contract. Physical Epic 3 acceptance remains open. No Epic 4 firmware changes or deployments were made.

## 2026-12-29 · Epic 3 signed OTA

[Release run 52625409848](https://github.com/sphillips-1/GoblinPet/actions/runs/52625409848)
for main `48930b1765001888d8f59dde2164a0e20e37799b` succeeded on both Ant
and Cat. Each job reported authenticated upload and signed post-reboot checks,
including the device seat. The workflow did not independently attest the
running image's SHA. Physical display, touch, save/power-loss and clock
recovery acceptance remain open on both devices.

## 2026-12-29 · Epic 3 merged

[PR #33](https://github.com/sphillips-1/GoblinPet/pull/33) merged at
`e86fe2f4bbe7fea2b7d6f98a1f47688d7f72bd39`. The
[host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401111)
passed with 96.99% C++ host logic line coverage. The
[synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401130)
and [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52623769550)
passed for both images. The main build skipped release approval and both
deployment jobs.

No OTA or physical testing took place. Private-art preview, display, touch,
NVS capacity and wear, power-loss and clock recovery, and signed OTA continuity
remain separate acceptance checks on both devices. See the
[Epic 3 tracker](epic-3-rise-of-the-tribe.md).

## 2026-12-29 · Epic 3 source integration

[PR #31](https://github.com/sphillips-1/GoblinPet/pull/31) is merged at
`1895fdc`. Epic 3 source adds projected warbands and automatic recruitment,
tribal combat with a GVC8 transaction, position-bound recruited leaders and
bounded camp and battle scenes.
The existing Ant/Cat targets, stable roster slots and device keys remain.
See [the Epic 3 tracker](epic-3-rise-of-the-tribe.md) for behavior and
remaining acceptance checks.

Run the new host tests and coverage gate, compile both firmware targets,
review the PR and verify the main private build after merge. Physical
display, touch, save/power-loss and signed OTA continuity require separate
acceptance. No deployment was authorized for this work.

## 2026-12-29 · Epic 2.4 camp integration

[PR #30](https://github.com/sphillips-1/GoblinPet/pull/30) merged at
`baef924`. The [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52610090622)
passed for both targets with approval and OTA jobs skipped.

The 2.4 source adds four tappable camp positions, role and activity markers,
animated leader portraits, and a shared activity menu. Appointed leaders use
stable slots and are excluded from ordinary scout rotation. Existing chief
care gestures and equipped artwork remain available. No save or protocol
format changes were needed.

[PR #31](https://github.com/sphillips-1/GoblinPet/pull/31) code revision
`119132c` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52613731400)
with 96.81% C++ line coverage and [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52613730731).
Both local synthetic builds and focused host regressions also passed.
Private native 320x240 previews were inspected outside Git. Physical display,
touch, save and OTA acceptance remain outstanding. The owner authorized
merging this PR after tests pass. Verify the main private build after merge.
No release was authorized.

## 2026-12-29 · Epic 2.3 archetype combat

[PR #29](https://github.com/sphillips-1/GoblinPet/pull/29) merged at
`4a4a708`. The [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52600423426)
passed for both targets with approval and OTA jobs skipped. No deployment
was authorized. Epic 2.3 starts from that source baseline.

[PR #30](https://github.com/sphillips-1/GoblinPet/pull/30) adds GVC6
combat snapshots and independent leader duels and battles. Role passives
affect player power only. A single die and fixed enemy power determine the
saved outcome. Defeat leads to recovery without permanent loss.

Code revision `d89449f` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52603153162)
with 96.54% C++ line coverage, 100% combat-header coverage and 96.44%
training-header coverage. [Synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52603153285)
and both local synthetic builds passed. The initial firmware compile caught
an overload ambiguity, corrected before the passing build.

Owner merge, the main private build and physical acceptance remain pending.
GVC6 cannot be read by older firmware. NVS wear, display/touch and signed
OTA continuity still need device validation. No release was authorized.

## 2026-12-29 · Epic 2.2 specialist training and mentoring

The verified 2.1 main build passed after [PR #28](https://github.com/sphillips-1/GoblinPet/pull/28).
GVC5 preserves existing activity snapshots and converts verified cohort
credit into per-slot progress. Four independent leader timers share one
verified save record. Five matching mentoring sessions unlock a permanent
follower role after confirmation. See the [save contract](save-migration.md)
and [Epic 2 tracker](epic-2-inner-circle.md).

Code revision `184979b` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52598672574)
with 96.79% C++ line coverage and 97.37% training-header coverage.
[Synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52598672689)
and both local synthetic builds passed. Host regression binaries also passed
locally. [PR #29](https://github.com/sphillips-1/GoblinPet/pull/29) merged.
Private firmware, signed OTA and physical acceptance remain separate gates.
The larger GVC5 record needs NVS capacity and wear checks on both devices.
Do not downgrade after GVC5 is written. No deployment was authorized.

## 2026-12-29 · Epic 2.1 leader appointments

The owner confirmed 25 earned whole practice-equivalents for lieutenant
eligibility, including verified prior mentoring and warleading quarter credits.
GVC4 preserves the existing chief, activity and cohort credit and adds
permanent, explicitly confirmed leader roles and three stable-slot
appointments. The Circle menu provides a guided choice flow. See the
[Epic 2 tracker](epic-2-inner-circle.md) and [save contract](save-migration.md).

The [PR #28](https://github.com/sphillips-1/GoblinPet/pull/28) code revision
`365a07a` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52590255298)
with 97.14% C++ line coverage and [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52590255272).
Both local synthetic targets also compiled before the shared-pixel refactor.
Private firmware, signed OTA and physical acceptance remain separate gates.
Do not downgrade after GVC4 is written. No deployment was authorized.
After owner merge, verify the main private build before beginning 2.2.

## 2026-12-29 · Epic 1 milestone 5 — visual milestones and acceptance

Verified current main `7d3ef4a223ba09af84f1ed50ecfbd8649d8ca7c5` after
[PR #26](https://github.com/sphillips-1/GoblinPet/pull/26); its final
[host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52567605566)
and [synthetic compile](https://github.com/sphillips-1/GoblinPet/actions/runs/52567605588)
passed. [Private build-only run 52568355283](https://github.com/sphillips-1/GoblinPet/actions/runs/52568355283)
passed both targets; approval and deployment skipped. No dispatch for this
main SHA observed. Last verified authorized signed deployment remains
[run 52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955).
Main metadata indicates required checks are not enforced; no settings
modified. The local source snapshot tree was compared to exact main.

Branch `epic1/visual-milestones`: cosmetic bronze clasp, iron armor,
jeweled headpiece and final gold regalia at 1/4/9/25 whole earned
practice-equivalents. Provisional thresholds and visuals, not owner
preferences. Existing Pipmere/Iriwick identity and original weapon art,
stable roster IDs and GVC3 format retained. No new keys, provisioning,
inventory, save migration, manual claims or cap on automatic progression.
The same modular renderer is used in Chief portrait (idle/training/
mentoring/recovery), idle camp and duel/warleading; camp away exclusion
and original bedtime sleeper remain. New large direct touch rectangles
and Back at upper left in activated Chief menu; old activation/skull
screens retained. Shared battle renderer keeps chief foreground after
effects. No Epic 2 or multiplayer work.

Full host integration and unchanged coverage quality gate passed: 52
Python tests, 17 C++ host executables, Node simulation, three renderer
regressions and compile-time clock. C++ 96.81% (1184/1223),
equipment 11/11, training 204/204, deployment 91.33% / 70.59% and
console 85.07% / 84.78%. A two-seat integration test earns milestones
through personal/mentoring/duel/warleading, cancels without reward,
interrupts the final award and reopens the same GVC3 at exactly 25;
further exercise earns progress at 26 with no cosmetic cap. Original
archive and provisioning untouched in fixture. Both PlatformIO 6.1.19
synthetic firmware builds passed: Ant 128,740 RAM / 1,250,517 flash,
Cat 128,740 RAM / 1,254,093 flash bytes. Initial compile caught a
C++11 constexpr incompatibility and misplaced UI hit-test; both fixed
before the passing final builds. No production/private inputs or binaries
retained in Git.

32 native 320×240 actual shared renderer frames for both seats, including
the five gear tiers, training/mentoring/recovery, day/night camp and
duel/war. Camp frames exercise renderer layers and shared footer, not
the full hardware-dependent care path. Private assets remain on M920;
cloud preview frames use original geometric fixture art, not actual
licensed characters or tiles. Owner visual approval (including actual
art head/armor anchors and full animation on both LCDs) is outstanding.
See [Epic 1 acceptance matrix](epic-1-chieftain.md#integration-audit-and-owner-approval).
Do not mark physical migration, power-loss, clock, performance, touch or
signed OTA continuity accepted until authorized real-device checks on
both. No merge, release, live activation, device contact or Epic 2
authorization.

## 2026-12-29 · Epic 1 milestone 4 — duel and warleading

Verified main `a7b8b0d00a76059c2351d37dadfe156904b901f3` after
[PR #25](https://github.com/sphillips-1/GoblinPet/pull/25); no open pull
requests at startup. Its hosted
[checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52560837023)
and [synthetic compile](https://github.com/sphillips-1/GoblinPet/actions/runs/52560836985)
passed. [Build-only run 52563286909](https://github.com/sphillips-1/GoblinPet/actions/runs/52563286909)
passed the private Ant/Cat build, skipping approval and both OTA jobs.
No workflow-dispatch release for that SHA was observed. The last verified
authorized release [52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955)
for [PR #23](https://github.com/sphillips-1/GoblinPet/pull/23) passed the
approval, private build and both signed deployment jobs. This is not actual
running-image SHA or hands-on activity continuity evidence.

Isolated source branch `epic1/duel-warleading`, [PR #26](https://github.com/sphillips-1/GoblinPet/pull/26): Chief > Duel/Battle >
Easy/Hard/Deadly skulls. A durable GVC3 snapshot freezes one player d6 and
power scores versus fixed enemy strength. Old GVC1/GVC2 practice, mentoring
and in-flight timers survive atomic upgrade. Same exclusive chief/cohort
occupancy extends through non-cancelable battle and recovery. Victory or
defeat award and transition happen in one verified write; recovery has
no further reward and can consume elapsed trusted time across phase
boundaries. No permanently lost characters/progress, archive mutation,
equipment milestone, new archetype, network or multiplayer changes.
All activity types use the existing phase-4 signed checkpoint path; OTA
has no gameplay-only exclusion. Provisional balance and record layout
are in [Epic 1](epic-1-chieftain.md) and [save migration](save-migration.md).

Rendered 12 native 320×240 Ant/Cat duel/group frames with actual shared
rendering logic and **original synthetic fixture sprites**; private
artwork is not available in this scratch environment. Firmware retains
the existing cache and uses the free-moving scout compositor plus
foreground chief/temporary marker, skulls, die, two health bars and
original foes. No generated artifacts or private data committed. Host
checks passed: 52 Python tests, 16 C++ host executables, Node console
simulation, three renderer regressions and compile-time clock. Unchanged
coverage gate: C++ 96.78% (1173/1212), training 204/204, combat 29/29,
activation 101/102; deployment 91.33% / 70.59%, console 85.07% / 84.78%.
Local PlatformIO 6.1.19 synthetic builds passed: Ant 128,740 RAM /
1,248,513 flash; Cat 128,740 RAM / 1,252,017 flash (bytes). The first
compile caught nested standard-library includes in the renderer; removed
those includes and reran both clean targets with the pinned public libs.
No private images or deployment; hosted checks on the final head are separate.

Physical acceptance remains outstanding for both devices: visual/touch
including five direct actions and skull cards, original art/foreground,
healthy NVS capacity and GVC2-to-GVC3 power interruptions, victory/defeat
and recovery across sleep/reboot/clock changes, signed OTA mid-combat
and mid-recovery. No downgrade once GVC3 is written. Verify hosted checks
and private build separately before authorized release. Next milestone
is Epic 1.5 equipment/headgear visual milestones and single-player
acceptance. No merge, release or device contact authorized.


## 2026-12-29 · Epic 1 milestone 3 — mentoring and permanent growth

Verified main `40de02fcd7ec7ef40907f6d1952ca24868db5bb6` after
[PR #24](https://github.com/sphillips-1/GoblinPet/pull/24); no open pull requests
at startup. The [build-only run 52557343166](https://github.com/sphillips-1/GoblinPet/actions/runs/52557343166)
passed private Ant/Cat builds, skipping approval and OTA. The preceding
[approved release 52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955)
for [PR #23](https://github.com/sphillips-1/GoblinPet/pull/23) main `392c953`
passed both device jobs, with authenticated upload and signed reboot in
both logs. Not evidence of physically tested activity continuity or actual
running image SHA.

Implemented one-tap personal Train or group Mentor. Mentoring occupies the
chief and every present archived follower; group members disappear from
idle camp during practice, with no reward to missing/unrescued slots.
GVC2 atomically upgrades GVC1 retaining existing personal practice/timer.
The separate compact cohort count represents per-slot progression exactly
while membership is immutable. Future roster changes must expand the
cohort count to existing slot-bound individual progression first. Award
and idle transition are atomic. Cancel before expiry earns nothing, Back
continues, sleep/reboot/OTA use the existing checkpoints and time trust.
No gameplay-phase OTA restriction. No changes to archive, legacy danger,
identity, provisioning, networking, duels, warleading, equipment or
multiplayer. Initial 5/10 minute durations, provisional asymptotic leader
and follower training speed bonuses, and square-number colored star tiers
are implementation balance choices; see [Epic 1](epic-1-chieftain.md).

Local checks: 52 Python (38 deployment/release, 9 console, 5 gate policy),
16 C++ host executables, Node console simulation, two renderer regressions
and compile-time idle clock passed. Coverage gate unchanged: C++ 96.54%
(1088/1127), training 148/148, growth 21/21, activation 101/102;
deployment 91.33% / 70.59%, console 85.07% / 84.78%.
PlatformIO 6.1.19 public synthetic builds passed: Ant 127,620 RAM /
1,240,237 flash; Cat 127,620 RAM / 1,243,733 flash (bytes). No private art
or binaries committed, no device contact. Synthetic fixtures do not prove
actual NVS identity/clock/touch/art behavior.

Branch `epic1/mentoring-permanent-growth`. Review hosted checks before any
authorized merge; private build-only run and release approval remain
separate. Physical acceptance: migration GVC1 to GVC2 under power loss,
cancel/finish exactly once, visual stars and progress readability, all
three buttons and away occupancy, healthy signed OTA mid-mentoring on both
devices. No downgrade to earlier gameplay after migration. Next milestone
after review is Epic 1.4, solo duel and warleading. No merge/release authorized.


## 2026-12-29 · Durable activity recovery

Based on main `392c953` after [PR #23](https://github.com/sphillips-1/GoblinPet/pull/23).
Kept the explicit activation journal, immutable archive and activity-tolerant
OTA. Legacy timed phases now checkpoint at transitions and every 30 seconds.
Version 2 of `ota-time1` adds a trusted UTC anchor and phase binding while
reading version 1. Training reconciles delayed SNTP trust with monotonic time.
See [save recovery](save-migration.md) for limits and downgrade precautions.
Physical power-loss, NVS wear, clock and signed OTA acceptance remain pending.
No device contact or release was authorized.

## 2026-12-29 · Activity-tolerant OTA

Source baseline: verified main `9fd8833077af173787c70c07719017cd44d8ab41`
([PR #22](https://github.com/sphillips-1/GoblinPet/pull/22) merged).
[Main build-only run 52549569761](https://github.com/sphillips-1/GoblinPet/actions/runs/52549569761)
successfully built both private images; approval and device jobs skipped.
Sean reported both devices in rescue events and requested release
independent of gameplay activity. Last verified live deployment remains
[PR #19](https://github.com/sphillips-1/GoblinPet/pull/19); running image
attestation is not available.

Changed the runner preflight to validate signed phase/captive/roster telemetry
rather than require idle. Retained identity, save health, OTA readiness,
artwork, minimum uptime, approved bundle, freshness, and reboot checks.
Authenticated app OTA now checkpoints training or legacy elapsed phase time
into the relevant durable record, preserves the existing rescue deadline,
flushes pending writable care/friendship, and aborts if checkpointing fails.
After reboot a legacy timer record is reused only for the matching seat,
revision, roster digest and danger record. No phase is canceled or reward
fabricated. Prior firmware lacks this elapsed record, so the first upgrade
cannot recover previously unrecorded phase elapsed; rescue UTC deadlines
still work when time is available. Nearby sessions reconnect after reboot.
If prior milestone 2 firmware is already installed its existing busy guard
still applies until the first eligible upgrade. Do not bypass it.

Public tests passed: 52 Python (38 deployment/release, 9 console, 5 coverage
policy), 15 C++ host executables, Node simulation, two renderer regressions
and compile-time clock. Unchanged gate passed with C++ 96.74%, OTA checkpoint
37/37 lines, deployment 91.33% / 70.59%, console 85.07% / 84.78%.
Both PlatformIO 6.1.19 synthetic images compiled (Ant 127,484 RAM /
1,236,725 flash; Cat 127,484 RAM / 1,240,213 flash, bytes). Private build,
actual OTA checkpoint/abort behavior and physical timer/captive preservation
remain unverified for this revision. No device contact or deployment.

Branch `fix/activity-safe-ota`; review its pull request before merging.
After approved merge and private build, obtain explicit release authorization
and verify independent signed reboot and active-event continuity on both
devices, then continue Epic 1.3. The gameplay-independent deployment rule
is recorded in AGENTS.md and the deployment runbook.


## 2026-12-29 · Epic 1 milestone 2 — safe activation and personal training UI

Verified main `44069026dfe387ca1be1eacb0889df431e7c707e`, [PR #20](https://github.com/sphillips-1/GoblinPet/pull/20) merged.
Its [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52439255542)
and [synthetic compile](https://github.com/sphillips-1/GoblinPet/actions/runs/52439255583)
passed; [main build-only run 52440344323](https://github.com/sphillips-1/GoblinPet/actions/runs/52440344323)
built both private images, approval and OTA skipped. Last signed live
deployment remains [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19) [run 52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339).

Milestone 2 integrates raw NVS, the checksummed seat/archive/danger-bound
Prepared/Active activation marker, strict legacy selection and boot recovery.
No migration merely on install; Chief > Begin only after safe Home handoff.
Original banks and danger are immutable from that point, without resetting
scout slots, chief, care/friendship, badges or provisioning. Legacy
dungeon/shop/danger/nearby gameplay pauses; no downgrade after activation.
The landscape UI keeps the selected chief art, offers one provisional
five-minute Train action, Cancel and Back, and shows progress/time without
exposing XP. Training continues while away from the screen or during
display sleep, with bounded checkpoints and trustworthy SNTP-only offline
credit. Signed idle preflight rejects busy phase 4; OTA handling is gated.

Validation: source retrieved from verified GitHub main (local scratch source
normalized CRLF for host tools; remote commit based on the exact main tree).
50 Python tests, Node console simulation, 14 host C++ executables, two
renderer regressions and compile-time idle-clock check passed. Unchanged
coverage floors passed: deployment 91.13% lines / 70.59% branches, console
85.07% / 84.78%, C++ 96.62% lines; activation 98/99 and danger 40/40.
PlatformIO 6.1.19 synthetic fixture builds passed: Ant 127,484 RAM /
1,235,817 flash bytes; Cat 127,484 RAM / 1,239,301 flash bytes. No release
images retained. No actual NVS, physical touch or display, device clock,
save capacity, power-loss or signed busy preflight tested on hardware.

Branch `epic1/safe-activation-training-ui`, open [PR #22](https://github.com/sphillips-1/GoblinPet/pull/22). No merge or deployment authorized. Sean requires a direct clickable link for every specific PR mentioned in user-facing updates and documentation; this rule is recorded in AGENTS.md and context.md.
Review the PR and hosted checks; before release require approved physical
acceptance plan for both independent devices (especially real NVS
interruption and rollback boundary). Next separate chat: Epic 1.3 mentoring,
permanent passive growth and visible stars/progress. Read current main,
PR status, AGENTS.md, context, this handoff, system map, Epic 1 and migration
contract. Do not treat practiced count as legacy level or assign an archetype
without the agreed future design.

## 2026-12-28 · Leader foreground in dungeon travel

The owner reported poor leader visibility during travel. Inspection also found that normal combat could restore protected pixels from a scanline already covered by scouts. The renderer now restores each line before drawing over the other, with the leader protected throughout outbound, return and rescue scenes. Attack effects and captives are composited before restoration. No save or gameplay rules changed.

The updated host regression exercises both overwritten scanlines. Build and physical acceptance are tracked separately. No release has been dispatched for this fix.

Both private Ant and Cat PlatformIO builds passed. An instrumented desktop comparison against an unobscured reference covered 270 combinations of device, travel/combat direction, frame and party size. All 330,420 protected pixels matched. Physical acceptance remains pending.

## 2026-12-28 · Role-aware dungeon combat

The owner approved the desktop layout direction after the rigid eight-scout layout proved visually unsatisfactory on Cat. Normal combat now uses up to 24 moving scouts, depth sorted and positioned by visual role. Swordsmen flank and face the boss; ranged and casters stay behind melee. Leader and boss pixels are restored after attack effects. Large-party selection preserves representation of present roles where possible. Travel, rescue, save data and outcomes are unchanged.

The public renderer regression covers bounds, depth ordering, role selection and positioning. Private desktop previews remain outside Git. Physical Cat and Ant acceptance requires a separately approved release and hands-on review.

The focused host regression passed. Isolated private PlatformIO builds passed for Ant and Cat, using 127,316 bytes of static RAM each and 1,225,389 / 1,228,753 bytes of flash respectively. No OTA or device contact occurred. The PR checks and the main-branch private release build remain separate gates.

## 2026-12-28 · Spaced dungeon combat

Cat's physical check found that the leader still looked covered after [PR #16](https://github.com/sphillips-1/GoblinPet/pull/16). Normal combat now shows up to eight spaced scouts while preserving the full party count and save. Travel and rescue layouts remain unchanged. Synthetic renderer tests and private desktop comparisons cover the revision. Physical acceptance and release remain pending.

## 2026-12-28 · Dungeon combat sprite occlusion

Physical Cat observation confirmed that a crowded fight can hide the leader and final boss. Combat now preserves their opaque pixels above the scout layer and separates the leader's normal-combat position from the boss. Travel and rescue layout remain unchanged. A synthetic host test covers scanline restoration. Private desktop comparisons stay outside Git. Physical acceptance and release remain pending.

## 2026-12-28 · Dungeon special-animation clipping

Pass the display width to the special-animation renderer to fix clipping beyond the screen midpoint. The public synthetic regression covers both directions and the right edge for 40- and 46-pixel canvases. No save, identity, color, scale or gameplay changes. Physical acceptance remains pending.

## 2026-12-28 · Build-only cutover complete

[PR #12](https://github.com/sphillips-1/GoblinPet/pull/12) merged at `a48b79d77bf4fbc57ac8b1bc88ed6f6d1ff578f8`. [Main run 52355056354](https://github.com/sphillips-1/GoblinPet/actions/runs/52355056354) compiled and validated both private images and published the verified bundle. Approval, Ant and Cat jobs were skipped. Read-only M920 verification confirmed the SHA identity, all six bundle file hashes and store mode 0700. Both environments restrict deployment to the exact main branch. The release environment has no secrets and repository variable `GOBLIN_LCD2_RELEASE_MODE` is `manual`. Existing device secrets were unchanged.

No release was dispatched or device contacted. The next separately authorized release must use the current main SHA and confirm signed reboot, save integrity, and physical display/touch. A later merge changes main and requires a fresh build-only run before an approved dispatch.

## 2026-12-28 · Synthetic firmware validation

Added a Linux PR compile check and a temporary, original geometric fixture
generator for the two LCD-2 targets. The check pins PlatformIO Core 6.1.19
and uses the existing Espressif32 6.9.0 profiles. It discards images and has no
deployment credentials or artifact upload. Production manifest validation and
the private M920 workflow remain unchanged.

[Synthetic Linux build 52354353705](https://github.com/sphillips-1/GoblinPet/actions/runs/52354353705)
passed for both targets at `dd258cd`. Ant used 127,036 bytes of static RAM
and 1,223,317 bytes of flash; Cat used 127,036 and 1,226,801 respectively.
The [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52354353578)
also passed. These sizes describe synthetic builds only.

The Windows host passed fixture generation, nine console tests, five
coverage-gate tests and the Node simulation. Its PlatformIO build failed with
`CreateProcess: No such file or directory`, and Windows lacks `fcntl` for
the release tests. Linux CI supplies the successful evidence. No saved
GoblinPet-linked Codex Cloud environment was listed. Select the repository in
Codex settings and verify a new linked task. No private art, device contact,
merge or deployment was used.

## 2026-12-28 · Epic 0 read-only deployment verification

For draft [PR #12](https://github.com/sphillips-1/GoblinPet/pull/12) at `ef93fbd`, verified the successful hosted PR check on the preceding revision, idle labelled M920 runner, private input hashes and available storage. GitHub currently has no release environment or approval-mode variable. The OTA environment permits all branches because no branch protection rules exist. Required PR checks are also unconfigured. No production build, release, merge, settings change or device contact occurred. See [verification and cutover checklist](epic-0-deployment-verification.md). Obtain authorization for configuration and merge, then verify the build-only main run before any separately authorized release.

## 2026-12-28 · Epic 0 artwork audit

Read-only manifest audit validated nine firmware inputs and 282 card files, all 291 hashes, 140 correctly sized PNG/RGB565 pairs, and no missing or extra card files. Local source inspection checked 18 classes and 100×100 frame cells. Private 320×240 source previews favor the approved Swordsman first choice provisionally, with Skeleton as fallback. Physical readability and license-document verification remain open. See [art inventory](art-inventory.md). No firmware, deployment, private assets or device state changed.

## 2026-12-28 · Epic 0 save migration design

Added a host-only versioned envelope, checksummed backups and journal, deterministic recovery and logical rollback. Owner selected discarding active legacy gold after provenance recording and preserving the current chief with future eligibility earned through new progression. The firmware does not call the migration engine. See [save migration](save-migration.md) for the contract and remaining activity handoff and hardware checks. No devices or releases were touched. PR checks provide host validation only.

## 2026-12-28 · Epic 0 read-only deployment verification

For draft [PR #12](https://github.com/sphillips-1/GoblinPet/pull/12) at `ef93fbd`, verified the successful hosted PR check on the preceding revision, idle labelled M920 runner, private input hashes and available storage. GitHub currently has no release environment or approval-mode variable. The OTA environment permits all branches because no branch protection rules exist. Required PR checks are also unconfigured. No production build, release, merge, settings change or device contact occurred. See [verification and cutover checklist](epic-0-deployment-verification.md). Obtain authorization for configuration and merge, then verify the build-only main run before any separately authorized release.

## 2026-12-28 · Epic 0 artwork audit

Read-only manifest audit validated nine firmware inputs and 282 card files, all 291 hashes, 140 correctly sized PNG/RGB565 pairs, and no missing or extra card files. Local source inspection checked 18 classes and 100×100 frame cells. Private 320×240 source previews favor the approved Swordsman first choice provisionally, with Skeleton as fallback. Physical readability and license-document verification remain open. See [art inventory](art-inventory.md). No firmware, deployment, private assets or device state changed.


## 2026-12-27 · Epic 0 release pipeline implementation
Draft [PR #12](https://github.com/sphillips-1/GoblinPet/pull/12) (unmerged), based on the existing main baseline `239bf4440bc4f3dc40060ec58307535bca4d7add`. Implemented independent Cat and Ant jobs with one shared validated build, one explicit approval job, selected-device credentials, private immutable release bundle / manifest fingerprint, per-device locks, bounded retention and stale-main checks before each transfer. Default private-repo mode is push-to-main build then explicit approved manual dispatch; native environment reviewers are opt-in after verifying plan and actual review history. No repository settings, firmware, device saves or provisioning changed; no authorized deployment or merge.

Cloud tests: 25 deployment/release tests (including simulated offline peer, missing peer credentials, stale-main rejection, frozen retry, corruption, approval, retention, lock isolation and actual public console imports); six console tests; Node console simulation; nine host C++ tests and compile-time idle clock passed. YAML parsed locally. Full firmware compile, live native approval/dispatch, M920 filesystem and device acceptance remain unverified. See [runbook](deployment.md) for the required owner configuration and first approved release. The old main workflow continues to operate until merge.

PR coverage follow-up: added 11 deployment boundary tests, three console HTTP tests, a synthetic animation decoder C++ test and five coverage-policy tests. The coverage-enabled cloud validation passes (36 deployment + 9 console + 5 gate Python tests, ten C++ executables, Node simulation and compile-time idle clock). Measured 91.13% deployment lines / 70.59% branches, 85.07% console lines / 84.78% branches and 94.59% C++ host lines. Coverage floors fail the existing PR check; job summary and source-only JSON/Markdown artifact published on CI. See [coverage](coverage.md) for scope and thresholds. Verify main required-check settings separately; no settings or release changed.

Other Epic 0 work: owner confirmed both Zerie packs and MutterPixel camp; use Swordsman first-choice Stealth and Skeleton fallback, crossed-daggers icon. License-document and physical readability checks, save migration contract (legacy eligibility/currency decision), synthetic cloud firmware build and performance baseline remain open. See [foundation](epic-0-foundation.md), [target design](tribal-redesign.md), [art inventory](art-inventory.md), and [TODO](../TODO.md). Keep draft until authorized release.

## Previous baseline
2026-12-24: `3702be0c1c915893d784b57a654e3238bce6f806` [PR #9](https://github.com/sphillips-1/GoblinPet/pull/9) continuous dungeon swarm. Main deployment run [51698194158](https://github.com/sphillips-1/GoblinPet/actions/runs/51698194158) reported success; physical acceptance was separate. The imported Homelab development and handoff rules remain in AGENTS.md.

## Updating this file
Replace current entry when work changes hands. Include date, goal, revision or workflow run, completed checks, uncertainty and next action. Keep longer history in Git; no private logs or credentials.
# Epic 4 handoff

The Living World integration adds GVCX migration, standing patrol controls,
running-time encounters, dynamic defense and permanent trophies. Use the
[Epic 4 guide](epic-4-living-world.md) for timing and acceptance details.
Verify the integration PR and main private build before recording build
evidence. Signed OTA and hands-on Ant/Cat acceptance require separate
authorization and remain open.
