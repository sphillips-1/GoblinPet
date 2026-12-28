# Session handoff

## 2026-12-27 · Epic 0 release pipeline implementation
Draft PR #12 (unmerged), based on the existing main baseline `239bf4440bc4f3dc40060ec58307535bca4d7add`. Implemented independent Cat and Ant jobs with one shared validated build, one explicit approval job, selected-device credentials, private immutable release bundle / manifest fingerprint, per-device locks, bounded retention and stale-main checks before each transfer. Default private-repo mode is push-to-main build then explicit approved manual dispatch; native environment reviewers are opt-in after verifying plan and actual review history. No repository settings, firmware, device saves or provisioning changed; no authorized deployment or merge.

Cloud tests: 25 deployment/release tests (including simulated offline peer, missing peer credentials, stale-main rejection, frozen retry, corruption, approval, retention, lock isolation and actual public console imports); six console tests; Node console simulation; nine host C++ tests and compile-time idle clock passed. YAML parsed locally. Full firmware compile, live native approval/dispatch, M920 filesystem and device acceptance remain unverified. See [runbook](deployment.md) for the required owner configuration and first approved release. The old main workflow continues to operate until merge.

Other Epic 0 work: owner confirmed both Zerie packs and MutterPixel camp; use Swordsman first-choice Stealth and Skeleton fallback, crossed-daggers icon. Private asset audit, save migration contract (legacy eligibility/currency decision), synthetic cloud firmware build and performance baseline remain open. See [foundation](epic-0-foundation.md), [target design](tribal-redesign.md), [art inventory](art-inventory.md), and [TODO](../TODO.md). Keep draft until authorized release.

## Previous baseline
2026-12-24: `3702be0c1c915893d784b57a654e3238bce6f806` PR #9 continuous dungeon swarm. Main deployment run [51698194158](https://github.com/sphillips-1/GoblinPet/actions/runs/51698194158) reported success; physical acceptance was separate. The imported Homelab development and handoff rules remain in AGENTS.md.

## Updating this file
Replace current entry when work changes hands. Include date, goal, revision or workflow run, completed checks, uncertainty and next action. Keep longer history in Git; no private logs or credentials.
