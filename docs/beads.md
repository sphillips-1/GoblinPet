# Beads workflow

Beads tracks actionable work and dependencies across Epics 0–4. [TODO](../TODO.md)
remains the milestone index and records completed history. The epic design
documents specify behavior and acceptance criteria. Add outstanding work to
the relevant epic, link real dependencies, and keep the TODO index aligned.
Avoid backfilling completed milestones unless traceability requires it.

## Start and finish work

Use Beads 1.4.1 with the repository's existing embedded Dolt configuration.
From the repository root, synchronize before working on another clone:

```sh
bd dolt pull origin
bd prime
bd ready
bd show <id>
bd update <id> --claim
```

Read the issue criteria before claiming. Record evidence and remaining gaps
in the issue and relevant handoff. Close an issue only when its acceptance
criteria are verified, using `bd close <id> --reason "<evidence>"`. Source
review, hosted checks, private builds, signed OTA and physical acceptance
are separate evidence. Preserve saves and obtain separate authorization for
releases and hardware work. Never close physical checks from a successful
build or signed reboot alone.

Before handing off, publish tracker changes and refresh the review export.

```sh
bd dolt commit
bd dolt push origin
bd export -o .beads/issues.jsonl
```

Commit and push the JSONL export and related documentation on a short-lived
branch for PR review. The shared Dolt Git ref is `refs/dolt/data`. The JSONL
is for review and interchange and does not contain full database history.
Check command results before reporting sync complete. Coordinate writers to
the same embedded database. If a pull or push reports conflicts, preserve
local work and reconcile with the other writer before publishing. Do not
force-push the tracker ref.

## Backups and boundaries

Use `bd backup init <private-path>` and `bd backup sync` for a full backup
to an approved private destination. Verify recovery with `bd backup restore`
in a separate scratch workspace. Keep database files, credentials, private
art and backups out of Git. Preserve the existing release gates and agent
instructions. Do not install Beads hooks or regenerate AGENTS.md.
