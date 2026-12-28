# GoblinPet

GoblinPet is a **device-only** Goblin Village game for the Waveshare LCD-2 **Ant** and **Cat** ESP32-S3 pets. Adventures, combat, saves and display rendering run on the devices; **no Raspberry Pi or M920 game server is involved**. Network access is used for maintenance and OTA.

## Repository contents

- `firmware/cyd/` — the deployable Cat/Ant firmware, including the chaotic dungeon swarm renderer.
- `tests/` — source and release tests.
- `scripts/goblin-lcd2/` — isolated M920 builder, authenticated OTA tooling and deployment tests.
- `.github/workflows/ci.yml` — safe, no-secrets PR checks and enforced host-code coverage on GitHub-hosted runners.
- `.github/workflows/deploy.yml` — build on every push/merge to main, one release approval, independent Ant and Cat deployment jobs.
- `docs/deployment.md` — mandatory one-time runner, input and environment setup.
- `docs/legacy-goblin-camp/` — historical design notes, **not** an active server architecture.

## Development and release

Start each session with [AGENTS.md](AGENTS.md) and the [shared development context](docs/context.md). Maintain the [handoff](docs/handoff.md), [current state](docs/current-state.md), [decisions](docs/decisions.md), [lessons learned](docs/lessons-learned.md) and [roadmap](docs/roadmap.md) as work progresses.

1. Work in a short-lived feature branch; open a PR against `main`.
2. PR checks run without access to device credentials or private artwork; full firmware compilation requires the private bundle on the M920.
3. Merging to `main` schedules the shared private build. Default manual mode requires one explicit approved workflow dispatch after that build; native reviewer mode waits for a single GitHub environment review if supported and configured.
4. The M920 builds and validates both images from the **exact triggering GoblinPet commit** once and freezes a private bundle. After one approval, separate Ant and Cat jobs preflight, upload and verify their device independently. Re-run only a failed device job against the frozen approved bundle.
5. A stale queued deployment refuses to flash if a newer commit has reached main.

No manual source SHA input, cross-repository CYD clone, separate device approvals or canary deployment. Partial updates remain possible; one device failure never prevents the other from running. One M920 runner queues jobs serially, with parallel eligibility for additional trusted runners. See [the runbook](docs/deployment.md) for approval setup and frozen private release retention. The old OTA workflow remains live until the split PR is explicitly merged.

## Firmware provenance

Initial migration source: [sphillips-1/CYD at commit f4b5180](https://github.com/sphillips-1/CYD/commit/f4b5180bab97f79f0a8a2546b16d8b4d8be10f7a) (the firmware successfully deployed to Ant and Cat on December 24, 2026). The initial migration preserves source file contents and paths; the **old mixed-project Git commit history is not yet rewritten into this dedicated repository**. Deployment tooling comes from `homelab-m920` as of commit `aa09575f662a49e54a3ee717c62684ad278f0440`.

The old `homelab-m920` manual OTA workflow remains available as a fallback **until the new pipeline has been configured and proved on both devices**. Do not launch both workflows concurrently. No source repository, old workflow or live device configuration is removed by this migration PR.

## Private inputs

Original/baked artwork, firmware binaries, OTA keys, Wi-Fi credentials, SD card bundles and runner receipts **must never be committed**. The existing private input bundle on the M920 remains outside the repository. See [deployment setup](docs/deployment.md).

## Project backlog

See [TODO.md](TODO.md). King and other legacy CYD projects are **out of scope**.

## Cloud development
Run `bash scripts/validate-cloud.sh` on Linux with Python 3, Node.js and G++ (C++17) for public CI-equivalent validation. No device access or private artwork is required. For the exact PR coverage gate, see [host-code coverage](docs/coverage.md). This does not prove embedded firmware builds. The private build boundary and production workflow remain as documented above.
See [Epic 0](docs/epic-0-foundation.md), [tribal redesign](docs/tribal-redesign.md) and [art inventory](docs/art-inventory.md).
