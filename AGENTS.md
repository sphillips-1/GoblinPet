# GoblinPet Agent Guide

This repository manages Goblin Village firmware for the Waveshare LCD-2 Ant and Cat and the separate Waveshare King 1.46 canary. Follow the development rules in the Homelab M920Q project, adapted to this device-only repository.

## Source of truth

Treat this repository as the authoritative source for Cat/Ant firmware, build configuration and deployment logic. Follow the existing layout and build targets (`camp-s3-ant` and `camp-s3-cat`). Read [architecture](docs/architecture.md), [deployment](docs/deployment.md), and the relevant firmware and tests before implementation. Historical Goblin Camp design documents are in [legacy-goblin-camp](docs/legacy-goblin-camp/); they are not an active server architecture.

The Waveshare King 1.46 has a separate game target and release workflow here. Use King as the canary for shared game releases before promoting the same source revision to Ant or Cat. King does not validate LCD-2 hardware. Keep the original Guition CYDs and browser Goblin Camp outside this repository's release scope. Do not change or reinstate browser or server gameplay from this repository. Preserve existing firmware paths, device identities, save keys and stable content IDs; version save, content and protocol formats independently.

## Storage boundary

Keep rebuildable source, build configuration and deployment logic in Git. Keep persistent game saves on their respective devices; private artwork, build inputs/cache, binaries, backups and diagnostics stay outside Git in the documented private M920 runner paths. Never commit game databases, device dumps, generated private assets, credentials, raw logs or other machine-specific state. See the [deployment runbook](docs/deployment.md) for the private input boundary.

## Change expectations

- **Every project change must be committed to Git and pushed to source control.** This includes firmware, configuration, scripts, workflows, documentation and fixes. Develop on a short-lived branch and submit a PR against `main`. Preserve existing branch work and local edits. Never leave a deployed change uncommitted or rely on a local-only patch. Keep credentials, private assets and runtime state outside Git as described above.
- **All deployments and rollbacks must go through GitHub Actions using a committed, reviewed source revision.** Never deploy directly over SSH, USB flashing, manual OTA or live edits as a substitute for the deployment workflow. If the workflow cannot deploy a change, fix the workflow through source control or report the blocker. Merging to main queues the shared private build; the split release workflow requires a single explicit dispatch approval (default) or native environment review (if configured). Independent device jobs use the exact approved bundle. Until the split workflow is merged, the old automatic OTA workflow is live; do not merge without authorization. Follow the runbook for retries and any documented recovery procedure; do not bypass the release pipeline. Use SSH for read-only diagnostics.
- **Link every specific pull request mentioned.** In user-facing messages (including progress updates and final summaries), handoffs, documentation, and reviews, use a clickable direct GitHub PR link such as `[PR #22](https://github.com/sphillips-1/GoblinPet/pull/22)`. Verify the repository and PR number before linking; if no PR exists yet, state that instead of inventing a link. Never report a bare PR number without its link.
- Prefer idempotent scripts and make them safe to run more than once where practical. Do not claim OTA is idempotent until supported by verified device evidence.
- Document architectural changes, avoid hard-coding secrets, and preserve existing deployment conventions unless there is a documented reason to change them.
- Run affected builds and tests for each milestone. Distinguish source review, public PR checks, private firmware compilation, signed OTA verification, and physical display/touch/save validation. A successful CI or OTA run alone is not hands-on acceptance. Follow the [host coverage quality gate](docs/coverage.md); add host-test coverage for new testable gameplay/deployment modules and update required scope explicitly. Do not weaken thresholds to bypass a failing check.
- Preserve device saves, Wi-Fi credentials and OTA identity. Require authenticated per-device preflight, healthy storage and a safe checkpoint before uploads. **Do not gate deployment on a gameplay activity or pending rescue.** Preserve/resume activity state across reboot, and fail closed on unsafe storage or conflicting maintenance; do not treat the pair as an atomic transaction.

## Network addresses

Consult the [Homelab network inventory](https://github.com/sphillips-1/homelab-m920/blob/main/docs/network-inventory.md) and the [GoblinPet runbook](docs/deployment.md) for known host/device addresses before asking the user or using addresses from older examples. Coordinate inventory updates with Homelab when an address changes; verify device identity before relying on a LAN address. Keep OTA secrets in the scoped GitHub environment.

## Beads tracking

Run `bd prime` and `bd ready` at session start. Use `bd show <id>` for acceptance
criteria and `bd update <id> --claim` when taking work. Close only verified
tasks. Follow the [Beads guide](docs/beads.md) for sync, backups and tracking
policy. Keep release and hardware rules in force. Do not install hooks or
regenerate this guide through Beads.

## Shared session context

At startup read [context](docs/context.md), [handoff](docs/handoff.md) and [current state](docs/current-state.md). Check the branch and recent changes before relying on the snapshot.

For substantive work, update affected guides and the handoff with checks and remaining work. Record significant rationale in [decisions](docs/decisions.md), reusable fixes in [lessons learned](docs/lessons-learned.md) and outstanding plans in [roadmap](docs/roadmap.md) (the canonical backlog is [TODO.md](TODO.md)). Keep secrets, raw chats and machine state out of Git.
