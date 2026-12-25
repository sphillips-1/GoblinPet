# Session handoff

## 2026-12-24 · Continuous dungeon swarm and shared development rules

Based on main commit `3702be0c1c915893d784b57a654e3238bce6f806`. [PR #9](https://github.com/sphillips-1/GoblinPet/pull/9) merged continuous, independent movement throughout dungeon travel and combat while preserving encounter timing, outcomes and save schema. The associated [main deployment run](https://github.com/sphillips-1/GoblinPet/actions/runs/51698194158) reports success.

This documentation change imports the Homelab [agent guide](https://github.com/sphillips-1/homelab-m920/blob/main/AGENTS.md) and shared-session conventions, adapted to GoblinPet. No firmware, server, private input or workflow edits are part of this change. No new hardware checks were performed.

Next: review this PR and its public checks; merge only when an automatic Cat/Ant deployment is acceptable. On both devices verify continuous movement across approach, combat and return, touch response and preserved saves. Check the [backlog](../TODO.md) against current evidence before starting another reliability or migration task.

## Updating this file

Replace the current entry when work changes hands. Include the date, goal, revision or workflow run, completed checks, unverified assumptions and next action. Keep longer history in Git and link to durable decisions. Never include private logs or credentials.
