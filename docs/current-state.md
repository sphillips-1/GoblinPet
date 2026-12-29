# GoblinPet system map

Repository baseline audited on 2026-12-28 at `d64498acb9fb1fafd3c45b92334d7919b4a17566` (PR [#19](https://github.com/sphillips-1/GoblinPet/pull/19)). This records repository evidence, not a live device observation. Check subsequent commits, Actions and device status before reporting current behavior.

| Area | Where to start |
| --- | --- |
| Game | Device-local Ant and Cat firmware in [firmware/cyd](../firmware/cyd/). Shared architecture and the continuous dungeon swarm are described in [architecture](architecture.md). |
| Saves | Independent device namespaces and stable roster slots; preserve saves, identities and existing provisioning when updating. |
| Public validation | [PR checks](../.github/workflows/ci.yml): public helper tests, console simulation, deployment isolation, and [enforced host-code coverage](coverage.md) with per-file/job summaries. No private artwork or device credentials. |
| Release | [Deploy workflow](../.github/workflows/deploy.yml) builds both images on main and requires explicit manual approval for independent Ant/Cat jobs using `goblin-lcd2-ota`. [Build-only cutover](epic-0-deployment-verification.md) passed; both live device jobs completed signed reboot verification on [run 52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339). See [runbook](deployment.md). |
| Private data | Artwork, firmware images, device secrets, local receipts and the runner cache remain outside Git. The M920 private build directory is documented in the runbook. |
| Historical references | [Legacy Goblin Camp](legacy-goblin-camp/README.md); no server is needed for GoblinPet gameplay. King and browser Camp are out of scope. |
| Epic 1 | [Chieftain activation and training](epic-1-chieftain.md). Milestone 2 adds journaled activation and a personal training screen to the LCD-2 source. Physical acceptance remains pending. |

**Last checked:** main build-only [52418223118](https://github.com/sphillips-1/GoblinPet/actions/runs/52418223118) and approved release [52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339) succeeded for the PR #19 merge SHA. Both device logs report authenticated upload and signed post-reboot checks. Running-image digest attestation and hands-on display/touch/save acceptance remain separate.
