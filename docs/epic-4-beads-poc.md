# Epic 4 — Beads proof of concept

Status: queued. This is a development-workflow experiment for [A Living World](tribal-redesign.md#epic-4--a-living-world). It does not change the approved game design or authorize implementation, installation, deployment or device contact.

## Purpose

Evaluate whether [Beads](https://github.com/gastownhall/beads) makes dependency tracking and session handoffs more reliable during Epic 4. Keep [TODO.md](../TODO.md) as the canonical backlog and the design, handoff and verification documents as the project record until an adoption decision is made.

## Trial

Run after the Epic 3 foundation is ready and Epic 4 work is authorized. Use a disposable, isolated local Git repository on the development machine with synthetic task descriptions. Check the installed CLI version and Windows support first. If installation is needed, use a verified release and follow the applicable installation authorization. Do not initialize Beads in the game repository during the trial. Use `bd init --skip-agents` in the scratch repository and verify the installed version's flags before use. Avoid agent setup hooks, shared remotes, private artwork, credentials and device data.

Model a small dependency graph using Epic 4 work such as patrol state, Readiness, pending encounters, reinforcement resolution and legendary trophies. Include separate host-test, Ant/Cat build and physical acceptance tasks. The sample graph is for evaluating the tool and does not set the final gameplay implementation order.

1. Create tasks with acceptance criteria and dependencies. Confirm `bd ready` excludes blocked tasks.
2. Claim a task, record progress and reopen the repository in a fresh session. Check `bd prime` and `bd show` for enough context to resume.
3. Close a prerequisite and confirm the dependent task becomes ready. Check that task history and remaining acceptance work are clear.
4. Review local storage, backup/restore and sync requirements. Beads uses Dolt; the JSONL export is not a database backup. Check whether a tested backup can be restored in the scratch environment.
5. Compare the trial with the current GitHub and Markdown workflow. Record setup effort, handoff clarity, dependency behavior and maintenance cost. Clean up only the disposable trial data once the result is recorded.

## Decision and acceptance

Pass if the fresh session can resume without reconstructing the conversation, readiness changes correctly, acceptance gates remain visible, and backup/restore and storage costs are understood. Record a short adopt/defer/reject recommendation in the handoff and decisions. If the trial is inconclusive, keep the current workflow.

Any later adoption needs a separate decision about repository integration, agent instructions, database backup and cross-machine sync. Preserve the existing agent guidance and release gates. The game remains device-local on Cat and Ant, with King and browser Camp outside scope. No firmware changes or OTA are part of this POC.
