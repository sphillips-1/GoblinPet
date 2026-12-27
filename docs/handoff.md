# Session handoff

## 2026-12-27 · Epic 0 kickoff
Baseline: main `239bf4440bc4f3dc40060ec58307535bca4d7add` (PR #11, dungeon scout scale). See [foundation audit](epic-0-foundation.md), [target design](tribal-redesign.md) and [asset inventory](art-inventory.md).

Started in a cloud scratch environment using GitHub repository source. Public validation passed: 10 deployment and six console Python tests, Node console simulation, nine executable host C++ tests and compile-time idle clock. PR CI wired to same script. Existing source art metadata points to considerable reused content; private licensed art/manifest unavailable here, so asset gaps are preliminary. Active local save is a fixed 80-byte roster/party format, not per-Goblin levels; confirm migration eligibility and currency handling before coding. No production workflow changes, firmware build or device deployment; no merge authorized.

Next: open actual repo-linked Codex Cloud environment and use `bash scripts/validate-cloud.sh`. Complete private manifest summary and migration contract, then test isolated per-device deploy jobs and single approval design without shipping. See [TODO](../TODO.md). Existing main deploys automatically, so keep PR draft until explicitly reviewed/authorized. All changes go through GitHub.

## Previous baseline
2026-12-24: `3702be0c1c915893d784b57a654e3238bce6f806` PR #9 continuous dungeon swarm. Main deployment run [51698194158](https://github.com/sphillips-1/GoblinPet/actions/runs/51698194158) reported success; physical acceptance was separate. The imported Homelab development and handoff rules remain in AGENTS.md.

## Updating this file
Replace current entry when work changes hands. Include date, goal, revision or workflow run, completed checks, uncertainty and next action. Keep longer history in Git; no private logs or credentials.
