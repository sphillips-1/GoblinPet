# GoblinPet system map

**King native rendering:** King retains a shared 320-pixel scene staging
sprite and composes a 412×412 RGB565 display sprite. Native camp controls and
secondary labels share the calibrated touch transform. The King canary guide
covers memory and timing instrumentation. Physical display, touch, timing,
idle wake and save acceptance remain open. No device release is authorized.

**King canary source:** The Waveshare 1.46 King has a separate round-screen
game profile and a King-only release workflow. LCD-2 promotion requires signed
King evidence for the same source revision. First installation, scoped
credential setup and physical acceptance remain open in Beads `gp-nlp.1`.
See [King canary releases](king-canary.md).

**Epic 4 source integration:** [PR #41](https://github.com/sphillips-1/GoblinPet/pull/41)
merged at `c4fd0e2870954a3b10ca3b5e8152d41928b3accb`. GVCX version 10 adds
durable encounters, defense snapshots, recovery and trophy records to GVC9
patrol state. The Ant/Cat UI provides patrol controls, Readiness, records and
mandatory encounter scenes. [Host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52642614828),
[synthetic builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52642614768)
and the [private main build](https://github.com/sphillips-1/GoblinPet/actions/runs/52642981204)
passed. The build skipped approval and deployment. Physical acceptance and
signed release remain pending in Beads `gp-ji8.16`. See
[Living World](epic-4-living-world.md) for validation boundaries.

**Latest signed release:** [run 52625409848](https://github.com/sphillips-1/GoblinPet/actions/runs/52625409848)
for main `48930b1765001888d8f59dde2164a0e20e37799b` passed authenticated
uploads and signed post-reboot device-seat checks on Ant and Cat. Running-image
SHA attestation and hands-on display, touch and save/power-loss acceptance
remain unverified.

**Epic 3:** [Rise of the Tribe](epic-3-rise-of-the-tribe.md) adds derived
warbands, automatic recruitment, tribal combat and camp evolution. GVC8 stores
the tribal snapshot and timer alongside existing progress and recruited
leader records. [PR #33](https://github.com/sphillips-1/GoblinPet/pull/33)
merged at `e86fe2f4bbe7fea2b7d6f98a1f47688d7f72bd39`.
[Host checks](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401111)
passed with 96.99% C++ coverage, as did
[synthetic builds](https://github.com/sphillips-1/GoblinPet/actions/runs/52623401130)
and the [main private build](https://github.com/sphillips-1/GoblinPet/actions/runs/52623769550).
Approval and deployment jobs were skipped in that build-only run. The later
signed release is recorded above. Physical acceptance remains pending.

Repository baseline audited on 2026-12-29 at `7d3ef4a223ba09af84f1ed50ecfbd8649d8ca7c5` ([PR #26](https://github.com/sphillips-1/GoblinPet/pull/26)). This records repository evidence, not a live device observation. Check subsequent commits, Actions and device status before reporting current behavior.

| Area | Where to start |
| --- | --- |
| Game | Device-local Ant and Cat firmware in [firmware/cyd](../firmware/cyd/). Shared architecture and the continuous dungeon swarm are described in [architecture](architecture.md). |
| Saves | Independent device namespaces and stable roster slots; preserve saves, identities and existing provisioning when updating. |
| Public validation | [PR checks](../.github/workflows/ci.yml): public helper tests, console simulation, deployment isolation, and [enforced host-code coverage](coverage.md) with per-file/job summaries. No private artwork or device credentials. |
| Release | [Deploy workflow](../.github/workflows/deploy.yml) builds both images on main and requires explicit manual approval for independent Ant/Cat jobs using `goblin-lcd2-ota`. [Build-only cutover](epic-0-deployment-verification.md) passed; both live device jobs completed signed reboot verification on [run 52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339). See [runbook](deployment.md). |
| Private data | Artwork, firmware images, device secrets, local receipts and the runner cache remain outside Git. The M920 private build directory is documented in the runbook. |
| Historical references | [Legacy Goblin Camp](legacy-goblin-camp/README.md); no server is needed for GoblinPet gameplay. Browser Camp remains out of scope. |
| Epic 1 | [Chieftain training core and milestones](epic-1-chieftain.md). Milestones 1 and 2 merged; activity-tolerant OTA release verified for both devices. Newer durable recovery merged; Milestone 3 mentoring merged and private build passed, not verified deployed. Milestone 4 merged ([PR #26](https://github.com/sphillips-1/GoblinPet/pull/26)) and private build passed, not verified deployed. Milestone 5 source in review; preview approval and physical acceptance pending. |

**Previous release:** main build-only [52418223118](https://github.com/sphillips-1/GoblinPet/actions/runs/52418223118) and approved release [52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339) succeeded for the [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19) merge SHA. Both device logs report authenticated upload and signed post-reboot checks. Running-image digest attestation and hands-on display/touch/save acceptance remain separate.

**[PR #20](https://github.com/sphillips-1/GoblinPet/pull/20) main:** build-only [52440344323](https://github.com/sphillips-1/GoblinPet/actions/runs/52440344323) succeeded; approval/OTA jobs skipped. At that point the last verified device deployment was [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19).

**[PR #22](https://github.com/sphillips-1/GoblinPet/pull/22) main:** [52549569761](https://github.com/sphillips-1/GoblinPet/actions/runs/52549569761) built both private images; release approval and OTA jobs skipped.

**Latest checked release:** [52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955)
for [PR #23](https://github.com/sphillips-1/GoblinPet/pull/23) main
`392c953` passed both authenticated transfers and signed reboot checks.
[Main build 52557343166](https://github.com/sphillips-1/GoblinPet/actions/runs/52557343166)
for [PR #24](https://github.com/sphillips-1/GoblinPet/pull/24)
built both private images, with approval and device jobs skipped.
This is workflow evidence, not running-image attestation or physical activity
continuity/acceptance.

**Milestone 3 current main:** [run 52563286909](https://github.com/sphillips-1/GoblinPet/actions/runs/52563286909)
passed private Ant/Cat builds; approval and both OTA jobs skipped. No
authorized release run observed for this main SHA. The earlier
[run 52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955)
remains the latest verified signed release in the available evidence.

**Milestone 4 main:** [run 52568355283](https://github.com/sphillips-1/GoblinPet/actions/runs/52568355283)
passed private Ant/Cat builds, approval and both device jobs skipped. No
authorized dispatch for this main SHA observed. Latest signed release
evidence remains [52555899955](https://github.com/sphillips-1/GoblinPet/actions/runs/52555899955).
