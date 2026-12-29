# Working on GoblinPet

Desktop and remote sessions should be able to continue each other's work from the repository without replaying private conversations. A missing detail from an earlier chat remains unknown. Record a preference as Sean's only when he has expressed it.

## Start a session

1. Check `git status -sb` and the latest commit. In a development clone, fetch origin when available and compare with `origin/main`. Preserve local edits and branch work. On a clean, tracking main branch, use `git pull --ff-only` to catch up. Verify the remote is GoblinPet, not the old CYD or Homelab repository.
2. Read the [handoff](handoff.md) and [system map](current-state.md). Check recent commits since the recorded baseline. Use [decisions](decisions.md) for rationale, [lessons](lessons-learned.md) for known failures and [roadmap](roadmap.md) for open work.
3. Read the relevant [architecture](architecture.md), [deployment runbook](deployment.md), firmware source, tests and workflows. If documentation and code disagree, identify the revision and distinguish configured behavior from observed device behavior.

## What to preserve

Both pets run the game locally and retain separate saves. Keep the existing Cat/Ant build targets, save namespaces, device IDs, Wi-Fi and OTA provisioning, and stable content identifiers. The M920 is a trusted runner, not the game server. King and the separate browser project are outside this repository's release scope. Historical design and implementation notes remain in [legacy-goblin-camp](legacy-goblin-camp/README.md).

## Pass work forward

Update the affected source document first. Summarize significant changes in the handoff with date, evidence, checks, remaining uncertainty and next action. Replace obsolete status and move durable rationale into decisions. Share through Git. Exclude raw chats, private logs, credentials, generated binaries and device state. Separate a successful hosted CI run, private compilation, signed deployment verification and hands-on testing in every handoff.

Sean requires a clickable direct GitHub link whenever a specific pull request is mentioned in user-facing updates or project documentation, including handoffs. Use the verified PR URL, with the PR number as the link label (for example, [PR #22](https://github.com/sphillips-1/GoblinPet/pull/22)); do not substitute a branch, commit, or workflow-run URL for a PR link.
