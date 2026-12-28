# GoblinPet system map

Repository baseline on 2026-12-24 at `3702be0c1c915893d784b57a654e3238bce6f806` (PR [#9](https://github.com/sphillips-1/GoblinPet/pull/9)). This records repository evidence, not a live device observation. Check subsequent commits, Actions and device status before reporting current behavior.

| Area | Where to start |
| --- | --- |
| Game | Device-local Ant and Cat firmware in [firmware/cyd](../firmware/cyd/). Shared architecture and the continuous dungeon swarm are described in [architecture](architecture.md). |
| Saves | Independent device namespaces and stable roster slots; preserve saves, identities and existing provisioning when updating. |
| Public validation | [PR checks](../.github/workflows/ci.yml): public helper tests, console simulation, deployment isolation, and [enforced host-code coverage](coverage.md) with per-file/job summaries. No private artwork or device credentials. |
| Release | [Deploy workflow](../.github/workflows/deploy.yml) builds both images on main and requires explicit manual approval for independent Ant/Cat jobs using `goblin-lcd2-ota`. [Build-only cutover](epic-0-deployment-verification.md) passed; live device jobs remain unverified. See [runbook](deployment.md). |
| Private data | Artwork, firmware images, device secrets, local receipts and the runner cache remain outside Git. The M920 private build directory is documented in the runbook. |
| Historical references | [Legacy Goblin Camp](legacy-goblin-camp/README.md); no server is needed for GoblinPet gameplay. King and browser Camp are out of scope. |

**Last checked:** the main deployment workflow for the baseline commit completed successfully ([run 51698194158](https://github.com/sphillips-1/GoblinPet/actions/runs/51698194158)). This is workflow-level evidence, not an independent device readback or a physical display inspection. Running-firmware digest attestation and visual acceptance remain separate checks. Update this map when architecture or verified operational state changes.
