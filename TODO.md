# GoblinPet TODO

## Migration / deployment
- [x] Register and test a **dedicated GoblinPet repository runner** on the M920 (separate from the existing homelab-m920 runner).
- [x] Verify existing main-only `goblin-lcd2-ota` environment secrets and configure the single `goblin-lcd2-release` gate / approval mode in this repository.
- [x] Verify the existing private art input bundle and Docker/PlatformIO access under the new runner account.
- [x] Run full private firmware build from GoblinPet and confirm both Cat and Ant binaries are valid.
- [x] Implement split release jobs, immutable private artifacts and mocked per-device retry/isolation checks in Epic 0 draft.
- [x] Verify M920 private release build/storage, gate routing and authorized live release ([PR #19](https://github.com/sphillips-1/GoblinPet/pull/19), [run 52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339)).
- [x] Deploy [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19) to both devices with authenticated upload and signed reboot verification.
- [ ] Complete physical visual, touch, save/power-loss and performance acceptance on both devices; signed OTA checks are not hands-on acceptance.
- [ ] Disable the old M920 manual Goblin Village OTA workflow **after** the new route is proven. Keep its deployment history.
- [ ] Preserve or migrate relevant filtered Git history from CYD, if desired; source snapshot and provenance are already retained.

## Reliability
- [ ] Implement automatic Wi-Fi reconnect and network recovery on Cat and Ant; Ant previously required a hardware reset.
- [ ] Add firmware build identity reporting (Git main SHA) in signed status for verified idempotent/skipped OTA deployments.
- [ ] Add automatic attested resume/skip logic; independent per-device jobs and frozen-artifact retries implemented in draft; live acceptance pending.
- [ ] Improve stage-specific, sanitized deployment errors and private runner diagnostics.
- [ ] Add bounded OTA transfer retry strategy that never flashes without full preflight, correct device identity, safe storage and checkpoint.
- [x] Remove activity-only OTA gates; checkpoint active training and legacy phase time before upload (source only).
- [ ] Verify authenticated OTA during rescue and personal training, and actual resumed timers/captives on both devices.
- [ ] Evaluate Cat's weak Wi-Fi signal during OTA (previously roughly -82 dBm).
- [ ] Document/test deliberate rollback to a pinned known-good source revision.

## Hardware / game
- [ ] Redesign Ant's case with a recessed, externally accessible RESET button/pinhole; no disassembly.
- [ ] Visually verify the chaotic auto-battler dungeon scene on both physical LCD-2 devices.
- [ ] Keep the entire game device-side; do not reinstate the obsolete Goblin Camp server.

## Tribal redesign (approved, single-player first)
- [x] Epic 0 — [PR host-code coverage quality gate](docs/coverage.md), baseline and reporting.
- [ ] Verify the existing `checks` job is required on `main`; extend measured host-test scope as new game logic is added.
- [ ] Epic 0 — [foundation](docs/epic-0-foundation.md): cloud build/test, artwork inventory, migration contract and independent release jobs.
- [ ] Epic 1 — [Rise of a Chieftain](docs/epic-1-chieftain.md):
  - [x] Milestone 1: inactive personal-training persistence core, exclusive occupancy, cancel, timer/reward and host fixtures ([PR #20](https://github.com/sphillips-1/GoblinPet/pull/20) merged; not deployed).
  - [x] Milestone 2 source: explicit activation/handoff, NVS/clock adapter and personal training UI ([PR #22](https://github.com/sphillips-1/GoblinPet/pull/22) merged; subsequent [PR #23](https://github.com/sphillips-1/GoblinPet/pull/23) release verified signed reboot of both).
  - [ ] Milestone 2 acceptance: authorized physical NVS/power-loss, clock, touch, save/roster, migration and OTA during activity checks on both devices before release.
  - [x] Milestone 3 source: mentoring, automatic passive growth, progress bars/stars.
  - [ ] Milestone 3 acceptance: authorized physical UI/touch, occupancy, v1-to-v2 NVS recovery, exact-once rewards, power loss and OTA mid-mentoring on both Ant and Cat.
  - [x] Milestone 4 source: solo duels and group warleading with chaotic combat, fixed enemy power, player die, skull choices and recovery ([PR #26](https://github.com/sphillips-1/GoblinPet/pull/26), merged).
  - [ ] Milestone 4 acceptance: authorized physical UI/art/touch, GVC2-to-GVC3 NVS recovery, battle-to-recovery exactly-once rewards, clock/power loss and OTA mid-battle/recovery on both devices.
  - [x] Milestone 5 source: finite cosmetic gear, animated Chief portrait, large shared touch rectangles, native fixture previews and integration audit.
  - [ ] Milestone 5 acceptance: owner preview approval, real private-art alignment and physical Epic 1 acceptance on both LCDs; actual NVS, activity recovery and approved signed OTA. Do not start Epic 2 or multiplayer until requested.
- [ ] Epic 2 — [Inner Circle](docs/epic-2-inner-circle.md): four permanent martial archetypes and elite specialists.
  - [x] Owner confirmed 25 earned practice-equivalents for present followers, including verified prior cohort credits.
  - [x] 2.1 appointments and archetypes: [PR #28](https://github.com/sphillips-1/GoblinPet/pull/28) merged; [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52595259659) passed without OTA.
  - [x] 2.2 specialist training and entourage mentoring: [PR #29](https://github.com/sphillips-1/GoblinPet/pull/29) merged; [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52600423426) passed without OTA.
  - [x] 2.3 archetype combat and passive abilities: [PR #30](https://github.com/sphillips-1/GoblinPet/pull/30) merged; [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52610090622) passed without OTA.
  - [x] 2.4 Inner Circle camp UI, visuals and integration source and native renderer tests.
  - [x] 2.4 hosted checks and synthetic Ant/Cat builds passed on [PR #31](https://github.com/sphillips-1/GoblinPet/pull/31).
  - [x] [PR #31](https://github.com/sphillips-1/GoblinPet/pull/31) merged. Verify the main private build separately.
- [ ] Epic 3 — [Rise of the Tribe](docs/epic-3-rise-of-the-tribe.md): four collective warbands, auto recruitment, group/tribal combat, camp evolution.
  - [x] Source for collective recruitment, tribal combat persistence and bounded camp/battle scenes.
  - [x] [Host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401111) passed with 96.99% C++ line coverage; [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401130) passed.
  - [x] [PR #33](https://github.com/sphillips-1/GoblinPet/pull/33) merged; [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52623769550) passed both images with approval and deploy jobs skipped.
  - [ ] Physical Ant/Cat acceptance and separately authorized signed release.
- [ ] Epic 4 — [A Living World](docs/epic-4-living-world.md): standing patrol, Readiness, mandatory pending events, dynamic reinforcements, legendary trophies. Track implementation tasks in Beads epic `gp-ji8`.
  - [x] GVC9 Living World state and migration source with host regression fixtures.
  - [x] Patrol, Readiness, encounter, defense, trophy and device UI source integration with GVCX migration and native regressions.
  - [x] [PR #41](https://github.com/sphillips-1/GoblinPet/pull/41) merged. [Host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52642614828), [synthetic builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52642614768) and the [private Ant/Cat build](https://github.com/sphillips-1/GoblinPet/actions/runs/52642981204) passed.
  - [ ] Physical Ant/Cat acceptance and separately authorized signed release.
- [ ] Single-player acceptance: balance, UI/art polish, physical tests on Ant and Cat and stable save migration.
- [ ] Epic 5 — [Rival Tribes](docs/epic-5-rival-tribes.md): started at owner request. Track work in Beads `gp-tnp`. Physical single-player acceptance remains open.
## Beads acceptance tracking

Completed milestones remain in this index. Beads tracks the outstanding work
below, including per-device acceptance evidence. Use `bd show <id>` for
criteria and `bd ready` for available tasks.

| Epic | Beads | Remaining work |
| --- | --- | --- |
| 0 | `gp-t8q` | Required checks, license review, cloud setup, physical performance/Stealth, legacy OTA retirement verification |
| 1 | `gp-72u` | Activation, mentoring, combat/recovery and integrated visual acceptance |
| 2 | `gp-d0c` | Integrated Inner Circle physical acceptance |
| 3 | `gp-147` | Tribal combat, camp and save recovery physical acceptance |
| 4 | `gp-ji8` | Living World physical acceptance |

Keep unrelated reliability and hardware tasks in their existing sections.
Use compatible saves and separately authorized releases for physical checks.

See [approved design](docs/tribal-redesign.md) and [source-based art inventory](docs/art-inventory.md).
