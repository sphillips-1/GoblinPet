# Session handoff

## 2026-12-29 · Epic 1 milestone 2 — safe activation and training

Based on main `44069026dfe387ca1be1eacb0889df431e7c707e` (PR #20).
[Main build 52440344323](https://github.com/sphillips-1/GoblinPet/actions/runs/52440344323)
succeeded; approval and both deployment jobs were skipped. No device contact or
release was authorized for this work.

The new activation journal preserves legacy banks and waits for existing
journeys and danger/rescue to settle. Separate live banks and the training
record retain the chief and stable slots. Manual training has cancel/back,
countdown, progress and exclusive leader occupancy. SNTP trust and monotonic
checkpoints govern elapsed time. See [Epic 1](epic-1-chieftain.md) and
[migration](save-migration.md).

Windows local firmware compilation encountered an illegal system DLL relocation
in the ESP toolchain. Linux [host checks and coverage](https://github.com/sphillips-1/GoblinPet/actions/runs/52442773066)
passed, including the activation and training fixtures. [Synthetic builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52442773060)
passed for Ant (127,556 bytes RAM, 1,235,329 flash) and Cat (127,556 RAM,
1,238,873 flash). These runs cover `d5e6efb`. Physical NVS, power-loss, clock,
display, touch and OTA acceptance remain pending. Do not merge or release
without authorization.

## 2026-12-28 · Epic 1 milestone 1 — persistent Chieftain training core

Based on verified main `d64498acb9fb1fafd3c45b92334d7919b4a17566` (PR #19).
Main build-only run [52418223118](https://github.com/sphillips-1/GoblinPet/actions/runs/52418223118)
and approved release [52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339)
succeeded; both independent device logs explicitly confirm authenticated upload
and signed post-reboot checks. Physical acceptance and firmware SHA attestation
remain separate. No live device contact during this task.

The [Epic 1 plan](epic-1-chieftain.md) captures the implementation audit,
independent milestones, and activation boundary. The first milestone adds
the host-tested seat-bound `chief1` persistence, manual personal training,
exclusive occupancy, checkpoint/resume, cancel without incomplete reward,
and exactly-once earned practice. It verifies committed migration read-only
and requires explicit initialization and safe handoff. Both LCD-2 targets
compile the header without activating it. No game saves, gold, archetypes,
visuals, networking, release logic or provisioned identity were changed.

Validation in the reconstructed, blob-verified Linux source snapshot:
50 Python tests (36 deployment, 9 console, 5 coverage policy), Node console
simulation, 13 host C++ executables, two synthetic renderer regressions and
compile-time idle-clock check passed. Coverage gate: deployment 91.13% lines /
70.59% branches, console 85.07% / 84.78%, C++ 96.17% lines; new training header
104/104 measured lines. PlatformIO 6.1.19 with pinned Espressif32 6.9.0 and
synthetic fixtures built both targets: Ant 127,316 bytes RAM / 1,225,481 flash;
Cat 127,316 bytes RAM / 1,228,977 flash. These are non-deployable synthetic
images, discarded after compilation. Private M920 compilation for this
revision and physical verification remain release gates.

Work is on `epic1/chieftain-training-core`. Do not merge or dispatch without
explicit owner authorization. Start the next separate chat after reviewing
the PR and its checks: **Epic 1.2 — safe activation and training UI**. Read
the current main, PR status, AGENTS.md, context, this handoff, system map,
Epic 1 and save-migration contracts; resolve the legacy activity/danger
handoff and prove initialization, NVS and clock trust before enabling
the new save path. Keep training/progression, combat and visual milestones
in separate chats/PRs with these same release boundaries.

## 2026-12-28 · Leader foreground in dungeon travel

The owner reported poor leader visibility during travel. Inspection also found that normal combat could restore protected pixels from a scanline already covered by scouts. The renderer now restores each line before drawing over the other, with the leader protected throughout outbound, return and rescue scenes. Attack effects and captives are composited before restoration. No save or gameplay rules changed.

The updated host regression exercises both overwritten scanlines. Build and physical acceptance are tracked separately. No release has been dispatched for this fix.

Both private Ant and Cat PlatformIO builds passed. An instrumented desktop comparison against an unobscured reference covered 270 combinations of device, travel/combat direction, frame and party size. All 330,420 protected pixels matched. Physical acceptance remains pending.

## 2026-12-28 · Role-aware dungeon combat

The owner approved the desktop layout direction after the rigid eight-scout layout proved visually unsatisfactory on Cat. Normal combat now uses up to 24 moving scouts, depth sorted and positioned by visual role. Swordsmen flank and face the boss; ranged and casters stay behind melee. Leader and boss pixels are restored after attack effects. Large-party selection preserves representation of present roles where possible. Travel, rescue, save data and outcomes are unchanged.

The public renderer regression covers bounds, depth ordering, role selection and positioning. Private desktop previews remain outside Git. Physical Cat and Ant acceptance requires a separately approved release and hands-on review.

The focused host regression passed. Isolated private PlatformIO builds passed for Ant and Cat, using 127,316 bytes of static RAM each and 1,225,389 / 1,228,753 bytes of flash respectively. No OTA or device contact occurred. The PR checks and the main-branch private release build remain separate gates.

## 2026-12-28 · Spaced dungeon combat

Cat's physical check found that the leader still looked covered after PR #16. Normal combat now shows up to eight spaced scouts while preserving the full party count and save. Travel and rescue layouts remain unchanged. Synthetic renderer tests and private desktop comparisons cover the revision. Physical acceptance and release remain pending.

## 2026-12-28 · Dungeon combat sprite occlusion

Physical Cat observation confirmed that a crowded fight can hide the leader and final boss. Combat now preserves their opaque pixels above the scout layer and separates the leader's normal-combat position from the boss. Travel and rescue layout remain unchanged. A synthetic host test covers scanline restoration. Private desktop comparisons stay outside Git. Physical acceptance and release remain pending.

## 2026-12-28 · Dungeon special-animation clipping

Pass the display width to the special-animation renderer to fix clipping beyond the screen midpoint. The public synthetic regression covers both directions and the right edge for 40- and 46-pixel canvases. No save, identity, color, scale or gameplay changes. Physical acceptance remains pending.

## 2026-12-28 · Build-only cutover complete

PR #12 merged at `a48b79d77bf4fbc57ac8b1bc88ed6f6d1ff578f8`. [Main run 52355056354](https://github.com/sphillips-1/GoblinPet/actions/runs/52355056354) compiled and validated both private images and published the verified bundle. Approval, Ant and Cat jobs were skipped. Read-only M920 verification confirmed the SHA identity, all six bundle file hashes and store mode 0700. Both environments restrict deployment to the exact main branch. The release environment has no secrets and repository variable `GOBLIN_LCD2_RELEASE_MODE` is `manual`. Existing device secrets were unchanged.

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

For draft PR #12 at `ef93fbd`, verified the successful hosted PR check on the preceding revision, idle labelled M920 runner, private input hashes and available storage. GitHub currently has no release environment or approval-mode variable. The OTA environment permits all branches because no branch protection rules exist. Required PR checks are also unconfigured. No production build, release, merge, settings change or device contact occurred. See [verification and cutover checklist](epic-0-deployment-verification.md). Obtain authorization for configuration and merge, then verify the build-only main run before any separately authorized release.

## 2026-12-28 · Epic 0 artwork audit

Read-only manifest audit validated nine firmware inputs and 282 card files, all 291 hashes, 140 correctly sized PNG/RGB565 pairs, and no missing or extra card files. Local source inspection checked 18 classes and 100×100 frame cells. Private 320×240 source previews favor the approved Swordsman first choice provisionally, with Skeleton as fallback. Physical readability and license-document verification remain open. See [art inventory](art-inventory.md). No firmware, deployment, private assets or device state changed.

## 2026-12-28 · Epic 0 save migration design

Added a host-only versioned envelope, checksummed backups and journal, deterministic recovery and logical rollback. Owner selected discarding active legacy gold after provenance recording and preserving the current chief with future eligibility earned through new progression. The firmware does not call the migration engine. See [save migration](save-migration.md) for the contract and remaining activity handoff and hardware checks. No devices or releases were touched. PR checks provide host validation only.

## 2026-12-28 · Epic 0 read-only deployment verification

For draft PR #12 at `ef93fbd`, verified the successful hosted PR check on the preceding revision, idle labelled M920 runner, private input hashes and available storage. GitHub currently has no release environment or approval-mode variable. The OTA environment permits all branches because no branch protection rules exist. Required PR checks are also unconfigured. No production build, release, merge, settings change or device contact occurred. See [verification and cutover checklist](epic-0-deployment-verification.md). Obtain authorization for configuration and merge, then verify the build-only main run before any separately authorized release.

## 2026-12-28 · Epic 0 artwork audit

Read-only manifest audit validated nine firmware inputs and 282 card files, all 291 hashes, 140 correctly sized PNG/RGB565 pairs, and no missing or extra card files. Local source inspection checked 18 classes and 100×100 frame cells. Private 320×240 source previews favor the approved Swordsman first choice provisionally, with Skeleton as fallback. Physical readability and license-document verification remain open. See [art inventory](art-inventory.md). No firmware, deployment, private assets or device state changed.


## 2026-12-27 · Epic 0 release pipeline implementation
Draft PR #12 (unmerged), based on the existing main baseline `239bf4440bc4f3dc40060ec58307535bca4d7add`. Implemented independent Cat and Ant jobs with one shared validated build, one explicit approval job, selected-device credentials, private immutable release bundle / manifest fingerprint, per-device locks, bounded retention and stale-main checks before each transfer. Default private-repo mode is push-to-main build then explicit approved manual dispatch; native environment reviewers are opt-in after verifying plan and actual review history. No repository settings, firmware, device saves or provisioning changed; no authorized deployment or merge.

Cloud tests: 25 deployment/release tests (including simulated offline peer, missing peer credentials, stale-main rejection, frozen retry, corruption, approval, retention, lock isolation and actual public console imports); six console tests; Node console simulation; nine host C++ tests and compile-time idle clock passed. YAML parsed locally. Full firmware compile, live native approval/dispatch, M920 filesystem and device acceptance remain unverified. See [runbook](deployment.md) for the required owner configuration and first approved release. The old main workflow continues to operate until merge.

PR coverage follow-up: added 11 deployment boundary tests, three console HTTP tests, a synthetic animation decoder C++ test and five coverage-policy tests. The coverage-enabled cloud validation passes (36 deployment + 9 console + 5 gate Python tests, ten C++ executables, Node simulation and compile-time idle clock). Measured 91.13% deployment lines / 70.59% branches, 85.07% console lines / 84.78% branches and 94.59% C++ host lines. Coverage floors fail the existing PR check; job summary and source-only JSON/Markdown artifact published on CI. See [coverage](coverage.md) for scope and thresholds. Verify main required-check settings separately; no settings or release changed.

Other Epic 0 work: owner confirmed both Zerie packs and MutterPixel camp; use Swordsman first-choice Stealth and Skeleton fallback, crossed-daggers icon. License-document and physical readability checks, save migration contract (legacy eligibility/currency decision), synthetic cloud firmware build and performance baseline remain open. See [foundation](epic-0-foundation.md), [target design](tribal-redesign.md), [art inventory](art-inventory.md), and [TODO](../TODO.md). Keep draft until authorized release.

## Previous baseline
2026-12-24: `3702be0c1c915893d784b57a654e3238bce6f806` PR #9 continuous dungeon swarm. Main deployment run [51698194158](https://github.com/sphillips-1/GoblinPet/actions/runs/51698194158) reported success; physical acceptance was separate. The imported Homelab development and handoff rules remain in AGENTS.md.

## Updating this file
Replace current entry when work changes hands. Include date, goal, revision or workflow run, completed checks, uncertainty and next action. Keep longer history in Git; no private logs or credentials.
