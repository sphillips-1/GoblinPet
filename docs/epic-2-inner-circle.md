# Epic 2 — The Inner Circle

## Baseline and release boundary

The epic started from main `decc0a1` ([PR #27](https://github.com/sphillips-1/GoblinPet/pull/27)).
The 2.1 merge baseline is `1b5ea16` ([PR #28](https://github.com/sphillips-1/GoblinPet/pull/28)).
Its [main build-only run](https://github.com/sphillips-1/GoblinPet/actions/runs/52595259659)
compiled both private images. The last verified signed release remains
[PR #23](https://github.com/sphillips-1/GoblinPet/pull/23),
[run 52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955).
Later Epic 1 work is merged in source; the build-only run does not establish
that it is installed. Signed reboot checks do not establish physical acceptance
or running-image identity. Both devices still need hands-on display, touch,
NVS interruption, clock, save and active-OTA acceptance.

Scope is Waveshare LCD-2 Ant and Cat only. Keep the existing Chieftain,
stable slot IDs, device identities, save namespaces and provisioning. Keep
private artwork, binaries, credentials and device state outside Git. Use the
existing M920 GitHub Actions release route only with explicit authorization.
Browser Goblin Camp, King, multiplayer and Epic 3 are excluded.

## Eligibility decision — confirmed

The immutable legacy archive has no individual levels. Epic 1 tracks actual
mentoring and group-combat credit for the present cohort; it does not infer
levels from class, rescues, gold or historical CYD saves. The design calls for
an earned equivalent of the old progression cap, but current growth has no
gameplay cap.

The owner confirmed that a present ordinary follower qualifies at 25 earned
whole practice-equivalents, the final Epic 1 equipment milestone. Count
existing GVC3 mentoring and group-combat quarter credits for the immutable
present slots. Preserve fractional credit. Legacy class, rescue count and
gold do not confer eligibility. Appointments and permanent archetype choices
require explicit confirmation. Each of the four leaders has a distinct role.

## Milestones and dependencies

| Milestone | Work | Gate |
| --- | --- | --- |
| 2.1 Leader appointments and archetypes | After owner confirmation, preserve the current chief; add three initially vacant lieutenant positions and permanent Melee, Ranged, Stealth and Magic choices. Confirm each irreversible appointment and choice. Preserve stable follower identities and credit. | Versioned, seat/archive-bound migration; interrupted writes, old saves, invalid and future versions, occupancy and confirmation tests. No automatic appointment. |
| 2.2 Specialist training and mentoring | Build on the 2.1 roster. Give leaders dedicated training and their own entourage; followers earn matching permanent archetypes through repeated training. Maintain per-slot growth, diminishing marginal benefits, exclusive occupancy and real-time timers. | Atomic completion and reward, no incomplete credit, reboot/OTA and clock-loss tests, independent activities and stable participant snapshots. |
| 2.3 Combat passives | Build on persistent leader and follower roles and 2.2 activity ownership. Add complementary Melee defense, Ranged sustained damage, Stealth critical/evasion and Magic support/damage to existing duels and group combat. | Fixed enemy strength, player-side dice, skull choices and aggregate bars remain. Verify deterministic results, recovery, permanent progression and no permanent losses. |
| 2.4 Camp and integration | Build on stable leader positions and activity state. Show four positions, tappable leaders and individual screens, away/training/battle/recovery indicators, role silhouettes and icons, and Chieftain identity. | Native 320×240 firmware-renderer previews for both seats, touch/layout and full integration tests. Private-art and physical acceptance remain separate. |

For each milestone, start on verified current main after the preceding PR
merges. Use a dedicated branch, independent review, affected host tests,
coverage gates and both Ant/Cat builds. Update this tracker, handoff and TODO.
Commit and push, open a PR, monitor hosted checks and report the clickable PR
link, results and risks. Request owner merge unless the owner has already authorized it, and recommend whether to release.
Verify the merge and main build before advancing. Never merge or deploy without
explicit authorization. Main private builds and signed releases are separate.

## Persistence and integration requirements

* Preserve the immutable GVS3 archive and activation journal. Existing GVC3
  contains chief and cohort credit, activity, combat and recovery state.
  Preserve in-flight activities and their frozen outcomes on upgrade. Design
  migration before enabling independent groups; the cohort counters cannot
  represent divergent members after membership changes.
* Version save, content and protocol independently. Bind new records to the
  seat and archive, validate and read back writes, fail closed on corrupt,
  unknown or ambiguous state, and never reset progressed records. Protect
  exactly-once reward plus activity transition against restart and OTA.
* Keep gameplay-independent OTA: healthy busy activities checkpoint and resume;
  unsafe storage and incomplete activation still block transfer. Preserve
  legacy keys, care, badges, artwork and Wi-Fi/OTA provisioning. Do not
  downgrade to firmware unable to read newer saves.
* Reuse existing art and role candidates, including Swordsman for Stealth
  with Skeleton as fallback. Keep crown and recognized chief identity.
  Generate previews outside Git with the firmware renderer and label fixture
  art clearly. Verify private artwork fit and actual panels separately.

## 2.2 implementation plan

Expand the verified GVC4 cohort into individual stable-slot credits before
assigning entourages. Retain fractional war credit and the original chief's
in-flight activity and combat snapshot. Keep activity and reward changes in
one verified save transaction. Assign each unappointed present follower to
one leader, and freeze the participating slots for each timed activity.
Appointment and redistribution wait until all activities are idle.

Specialist mentoring records matching sessions for each participant and
archetype. Five completed matching sessions unlock that role for an ordinary
follower. A separate confirmation makes the role permanent. Canceled sessions
grant no credit. Historical cohort credit grants no matching sessions or role.
Untrained eligible followers may still be appointed directly through the
confirmed 2.1 flow. A follower with a permanent role can only be appointed
to that role. Thresholds are balance settings and can be tuned in source.

Use bounded clock checkpoints and force a checkpoint before authenticated
OTA. Track write size and NVS wear as physical acceptance items. Continue
to support the existing chief's combat and recovery during this milestone.

## 2.3 combat design

Each leader can duel alone or lead their assigned entourage. Melee adds
frontline defense, Ranged adds sustained pressure, Stealth gains critical
power on a die of 5–6 and evasion on 1, and Magic adds damage and group
support. Personal passive strength improves at 5 and 20 whole practice
equivalents. Each distinct trained companion role adds one group support
point, with no stacking within a role. These balance values are provisional.

The single player die, effective player power and fixed enemy power are
saved at fight start. Existing fights retain their original outcomes.
Concurrent fights use separate leader timers and frozen participant masks.
Defeat awards fractional progress and leads to recovery without permanent
loss. Recovery never awards a second time. GVC6 extends GVC5 with the
lieutenants' combat snapshots while retaining the same save key.

## Progress

- [x] Audit source, design, migration and release evidence; establish baseline.
- [x] Owner confirms 25 earned whole practice-equivalents, including existing GVC3 cohort credit.
- [x] 2.1 source and independent review, host coverage and synthetic builds.
  [PR #28](https://github.com/sphillips-1/GoblinPet/pull/28) code revision
  `365a07a` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52590255298)
  with 97.14% C++ line coverage and
  [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52590255272).
  Owner merged the PR. The main private build passed with approval and OTA
  jobs skipped. No release was authorized.
- [x] 2.2 implementation, review and checks on [PR #29](https://github.com/sphillips-1/GoblinPet/pull/29).
  Code revision `184979b` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52598672574)
  with 96.79% C++ line coverage and [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52598672689).
- [x] 2.2 owner merge and [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52600423426).
  Main `4a4a708` contains [PR #29](https://github.com/sphillips-1/GoblinPet/pull/29).
  Approval and OTA jobs skipped. No release was authorized.
- [x] 2.3 implementation, review and checks on [PR #30](https://github.com/sphillips-1/GoblinPet/pull/30).
  Code revision `d89449f` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52603153162)
  with 96.54% C++ line coverage and [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52603153285).
- [x] 2.3 merge and [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52610090622).
  Main `baef924` contains [PR #30](https://github.com/sphillips-1/GoblinPet/pull/30).
  Both images built. Approval and OTA jobs skipped.
- [x] 2.4 source integration and native renderer fixtures. Four stable positions
  appear in camp, with tappable leaders and vacancies, role weapons and badges,
  activity indicators, and animated individual portraits. The chief retains
  equipped art and care gestures. The camp bounds visible ordinary scouts to
  keep leaders readable. No save or protocol format changes.
- [x] 2.4 source and host checks on [PR #31](https://github.com/sphillips-1/GoblinPet/pull/31).
  Code revision `119132c` passed [host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52613731400)
  with 96.81% C++ line coverage and [synthetic Ant/Cat builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52613730731).
  Both local synthetic builds and focused host regressions also passed.
- [ ] 2.4 merge and main private build. The owner authorized merging
  [PR #31](https://github.com/sphillips-1/GoblinPet/pull/31) after tests pass.
  No deployment was authorized.
- [ ] Integrated physical acceptance and separately authorized releases.
