# GoblinPet deployment and cutover runbook

## Scope and release contract

This is the **device-side** GoblinPet project. Ant, Cat and King run their own game and saves. The M920 is only a **trusted build/deployment runner**, not a game server. King uses the separate Waveshare 1.46 target and is the canary for shared game releases. See the [King release runbook](king-canary.md).

Healthy active gameplay remains eligible for authenticated application OTA.
The firmware checkpoints legacy phases or training before accepting image data.
Legacy checkpoints are also written on phase binding changes and every 30
seconds. A checkpoint failure aborts the update. See [save recovery](save-migration.md)
for version compatibility and offline clock limits. Do not downgrade across
checkpoint format versions.

- **Trunk based:** PRs target `main`; every push to main queues a shared private build. Manual workflow dispatch can select both, Ant or Cat, never an arbitrary SHA or external source checkout.
- **One release approval:** by default, a main push builds only. An authorized maintainer selects `main` in Actions, checks `approve_release`, and runs the workflow; the already validated same-SHA bundle is reused. On plans supporting required reviewers for private repositories, opt into the native single approval gate below to queue approval automatically after every main build.
- After approval, a read-only King canary check requires a fresh signed King status for the exact source revision. `Deploy Ant` and `Deploy Cat` then have the same prerequisites and no dependency on one another. With one M920 runner they queue serially; additional identically labelled trusted runners with shared private storage can run them simultaneously.
- Each job receives only its own device credentials and independently authenticates identity, valid game telemetry (any activity), healthy saves/OTA and LAN MAC before upload. One failure never cancels the other. Retry only the failed job with its original approved image.
- King validates the shared game revision. LCD-2 builds and per-device checks remain required. Automatic rollback, LCD-2 running-image attestation and atomic pair updates are not implemented. Private artwork, firmware, credentials and receipts remain on the M920; never upload them to GitHub artifacts.
- [PR #12](https://github.com/sphillips-1/GoblinPet/pull/12) merged at `a48b79d77bf4fbc57ac8b1bc88ed6f6d1ff578f8`. The first main run built both images and skipped approval and device jobs. Both environments now have exact main branch rules, and repository release mode is `manual`. See the [cutover evidence](epic-0-deployment-verification.md).

## One-time migration setup (manual repository/account configuration)

See the [2026-12-28 verification](epic-0-deployment-verification.md) for observed GitHub settings, M920 input checks, outstanding build evidence and the ordered cutover checklist. The initial audit found the credential environment was not main-only; the subsequent cutover configured exact main-only rules for both environments. [PR #19](https://github.com/sphillips-1/GoblinPet/pull/19) later completed a manual approved release with independent signed reboot verification.

### 1. Register a separate self-hosted runner

The existing M920 GitHub Actions runner is registered to `homelab-m920` and is **not automatically shared** with a new repository.

1. In **GoblinPet → Settings → Actions → Runners → New self-hosted runner**, follow GitHub's **Linux x64** instructions on the M920 under the existing `sean` account, but install to a **separate directory** such as `$HOME/actions-runner-goblinpet` so you do not disturb the existing homelab runner.
2. Configure a distinct runner name such as `goblinpet-m920` with **both custom labels `m920,goblinpet`** (in addition to GitHub's default `self-hosted`, `linux` and `x64`).
3. Use the `./svc.sh` commands supplied by GitHub to install and start the second runner service (under the intended user). Confirm the new runner shows **Online** in GoblinPet and the old runner still works.
4. Ensure its user has Docker access, Python 3, Git, tar, `iproute2`, `flock` and direct LAN routing to Cat and Ant. No additional game-server software is required.

Use GitHub's generated short-lived runner registration token. Never commit or paste it into logs or chat.

### 2. Verify local private build assets on the M920

The existing private runner directory is `$HOME/.local/share/goblin-lcd2`, owned by the runner user and mode `0700`; preserve it during migration. It must contain `inputs/manifest.json`, `inputs/firmware/` and `inputs/GoblinCamp/`, with the same SHA-256 allowlisted asset inventory the old workflow used.

The current isolated Docker build provisions Python 3.12, PlatformIO 6.1.19, gcc and Node; it mounts private assets **read-only** and does not mount the Docker socket or OTA secrets. The private PlatformIO cache remains under `$HOME/.local/share/goblin-lcd2/platformio`.

Confirm no licensed artwork or sensitive material was added to Git. Confirm the runner can read its private files and can reach both devices. **Do not change device provisioning, keys, save namespaces or Wi-Fi credentials.**

### 3. Configure the single approval and credential environments

Keep the existing **`goblin-lcd2-ota`** environment as the device-secret scope:

- Restrict deployments to `main`. Use the existing six environment secrets `GOBLIN_ANT_IP`, `GOBLIN_CAT_IP`, `GOBLIN_ANT_MAC`, `GOBLIN_CAT_MAC`, `GOBLIN_ANT_OTA_KEY` and `GOBLIN_CAT_OTA_KEY`. Verify the two devices have distinct IPs, MACs and keys; never copy values into repo-level secrets or Git.
- Each device step maps only its target's secrets. Do **not** configure additional required reviewers on this credential environment if using the new single gate; verify existing settings with the owner, never weaken a live protection rule silently.

Create **`goblin-lcd2-release`**, restricted to `main`, with no OTA secrets. Choose one approval mode in Settings → Secrets and variables → Actions → Variables:

- **Default/manual (private repositories without required reviewers):** leave `GOBLIN_LCD2_RELEASE_MODE` unset or set it to `manual`. Push builds both images but skips the gate and OTA jobs. In the Actions run list, verify the desired main build succeeded, then select the GoblinPet deploy workflow → Run workflow, choose `main` and target, and check `approve_release`. That dispatch is the one human approval for the current main SHA. An approved manual dispatch requires an existing validated bundle; if missing, run build-only first. An unchecked dispatch only builds; stale or non-main runs cannot flash. Restrict who can dispatch/merge via repository access. This is an explicit release action rather than an independent reviewer feature.
- **Native reviewer mode:** GitHub required reviewers for private repositories are plan-dependent; see [GitHub's environment docs](https://docs.github.com/en/actions/how-tos/deploy/configure-and-manage-deployments/manage-environments). Only after confirming support, configure a required reviewer on `goblin-lcd2-release`, optionally prevent self-review according to the owner's access model, and disable admin bypass where supported. Set repository variable `GOBLIN_LCD2_RELEASE_MODE=environment`. Every main push builds then waits for one approval in that environment; both device jobs follow. The gate checks the actual required-reviewer rule and recorded approval for the workflow run using the read-only Actions API, and fails closed if missing/unavailable. A manual dispatch in this mode still requires that native review. If the plan cannot provide the gate, use the explicit manual mode; never make the repository public just to obtain approval.

No approval tokens or OTA secrets are passed through job outputs, cache, Docker or GitHub artifacts. Only the exact source SHA and a release-manifest fingerprint are shared as non-secret job outputs. The gate has read-only permissions; only device steps are given their own environment credentials. Confirm branch restrictions and reviewer behavior in the repository UI before the first approved release; this PR did not modify account settings.

### 4. Pull-request and main workflows

`ci.yml` runs the no-secrets host test suite on GitHub-hosted runners. It does **not** receive or recreate the licensed private build bundle. A passing PR check is **not** evidence that full embedded firmware compiled.

The release workflow has five named jobs:

1. **Build and validate both images:** `run.sh build` checks exact main, runs deployment tests, archives the triggering commit, and compiles/validates both LCD-2 images through the existing isolated Docker builder. No OTA credentials or device access. If a valid immutable bundle for this SHA already exists, reuse it; an invalid existing bundle fails instead of silently replacing it.
2. **Approve release once:** accepts only explicit approved manual dispatch or recorded native environment review, verifies current main, and outputs the approved SHA and manifest fingerprint. No private inputs or device credentials on the hosted gate runner.
3. **Verify King canary:** checks the signed live King status and its private release receipt for the approved source revision. This job does not upload firmware. Configure the separate `goblin-king-ota` environment and install the King revision using the [King release workflow](king-canary.md) before approving LCD-2 promotion.
4. **Deploy Ant** and **Deploy Cat:** both depend on build, approval and the King canary check. Each invokes `run.sh deploy` with its own target, validates the selected image and frozen shared uploader/console against the approved manifest fingerprint, verifies current main and performs existing signed activity/identity/save/art checks, app-only upload, signed reboot and preservation verification. The other device is never contacted. A freshness check also runs immediately before upload. A newer push after an upload begins cannot safely retract that in-flight OTA.

In Actions, use **Re-run failed jobs** or **Re-run job** from the failed device's job to retry that device alone. Successful build/approval are reused. The retry will fail closed if main changed, approval output is missing, or the original bundle is expired, removed or corrupted; it never rebuilds, silently uses a different artifact, or changes the successful peer. If you deliberately want a new release, select the current main and explicit target using the normal approved workflow. No arbitrary older SHA deployment. A retry of an upload that succeeded but lacked reboot verification may re-upload because running-image identity is not yet attested; it still requires fresh full preflight.

### 4a. Private release storage and runner scaling

Under the existing runner-owned `0700` root `~/.local/share/goblin-lcd2`, each `releases/<40-character-source-sha>/` contains **only** both validated app images, the exact `espota.py` uploader, required console code/catalog, and a private checksummed manifest. No OTA secrets or raw art inputs are copied into the release bundle. Files are staged privately, verified, and atomically renamed into place; existing SHA bundles are never overwritten. The approved fingerprint pins the manifest itself; even a recreated bundle with a different fingerprint for the same SHA cannot be used on an old job retry. `run.lock` serializes builds sharing PlatformIO cache, `releases.lock` guards immutable publication/pruning against active readers, and `deploy-ant.lock` / `deploy-cat.lock` serialize uploads only to the same device. The release workflow also uses existing non-canceling main concurrency; GitHub may replace an older pending run with a newer pending run. Every device rechecks current main before upload.

Retention: keep at most 10 published SHA bundles; prune older bundles on successful new publication (also remove bundles older than 30 days then). A bundle over 30 days old is refused even if still present. Use a new reviewed main commit if the current bundle expired; do not delete/recreate it as an old job retry. An interrupted pre-publication staging directory may be removed with the build lock held, after confirming no active builder; never remove active releases. Existing private build/OTA logs and receipts remain in the runner root, subject to owner-managed retention. No GitHub artifact upload.

Today all jobs use the single labelled GoblinPet M920 runner and its local store. For more runners, use the same labels only after provisioning the same private root on a trusted shared filesystem (atomic same-filesystem rename and cross-host `flock` verified, runner UID/permissions consistent, private input/cache access and LAN routes verified). Otherwise a deployment job on another runner must fail closed on missing bundle, not rebuild or access another runner's workspace. Keep all jobs on the single runner until that setup is tested.

Private logs: `build-log.*`, `ota-ant-*.log`, `ota-cat-*.log`, `deployment-ant-*.json`, `deployment-cat-*.json`. Public logs omit credentials, LAN details and private content. The retained manifest fingerprint is a non-secret release identifier, not a raw artwork or firmware digest.

### 5. Cutover / Epic 0 verification

1. Keep the old homelab workflow intact until the new route is proven; never run both concurrently. Confirm the existing M920 runner and private inputs are ready.
2. Confirm the repository's approval mode and both environment branch/secret settings; no new runner or credential rotation is required. Ensure the private root has capacity for retained release bundles and supports the locks.
3. Review and explicitly authorize merging the draft. Default manual mode makes the first push a build-only run; native reviewer mode waits for approval. Validate both private images and the staged manifest after build.
4. Only when authorized and both devices are ready, approve one release. Confirm independent job results, signed reboot, save integrity, and physical display/touch. Test failed-job retry with one device temporarily unavailable only in an explicitly authorized device test, without weakening preflight. On a single runner, jobs queue; failure must not skip the other.
5. Only after both devices are proved on this route, deactivate redundant legacy manual OTA workflows if still active. Keep history and source provenance.

## Known limitations / follow-up work

The current firmware status does **not** cryptographically attest the running Git commit. The pipeline verifies OTA image hashes before upload and signed reboot/state afterward, but does **not** independently read back the running image digest. A selected device will be re-uploaded on an approved release rather than skipped based on an unverified running version. Implement attested firmware version/digest, skip/resume logic and better failure categories before calling the OTA system fully idempotent. Keep Wi-Fi auto-reconnect and external Ant reset access on the backlog.

### Epic 1.2 save compatibility (after the activation release)

Installing the firmware alone does not activate a save. Chief > Begin is
offered only after legacy Home/danger/nearby handoff. Once activated do not
deploy earlier mutable legacy gameplay or restore older banks; the legacy
firmware cannot interpret the activation marker. A migration-aware recovery
must be reviewed separately. Signed phase 4 means activated activity (training, mentoring, duel, warleading or recovery), pending activation recovery or nearby
occupancy. It is telemetry, not an activity exclusion. The revised preflight
permits all known gameplay phases and valid captive counts; incomplete save
activation reports OTA unavailable until recovery finishes. Before any authorized
release confirm physical storage capacity, backup integrity, NVS interruption
behavior and the on-screen activation/touch flow; source/CI checks cannot
establish these. See [save migration](save-migration.md).


### OTA during gameplay (owner requirement)

Deploy during healthy journeys, battles, returns, warnings, attacks,
missing-scout and rescue events, personal training, mentoring, duels, warleading and recovery. Do not require
children to finish or cancel activities before an approved release. Keep
the single release approval, exact current-main bundle/freshness check,
authenticated device seat/MAC, healthy save, signed OTA readiness, known
telemetry, artwork activation and minimum uptime checks unchanged in purpose.

The LCD-2's synchronous authenticated application OTA start callback now
checkpoints the game before accepting image data. It refuses non-app updates,
pending/conflicting artwork maintenance, unhealthy storage or incomplete save
activation. A failed checkpoint aborts the Update operation. All activated
activities use the verified GVC3 `chief1` checkpoint; do not downgrade to firmware
that cannot read it. Completion at a real deadline can atomically award credit
and enter recovery or idle; OTA itself never rolls or creates a reward. Legacy timed phases use a separate 40-byte version 2
GVO1 `ota-time1` record (reads the prior 32-byte version 1), bound to seat,
legacy revision, legacy digest, danger CRC and phases, with a UTC anchor. Elapsed travel/battle/return and attack/rescue are bounded to their
phase durations. No gameplay phase or reward is advanced for OTA. Boot restores
elapsed time only when the source still matches, retaining the original legacy
rescue deadline and captive slots. Old firmware does not write this record;
on the first upgrade from it, a legacy phase lacking persisted elapsed time
may restart. A rescue with a saved UTC deadline resumes against that deadline
when the clock is available. The record is optional and never alters the
migration archive; unknown/corrupt checkpoint data for a timed legacy save
fails closed. Activated activities use existing conservative UTC trust/monotonic rules.
Care and friendship writes pending at OTA are flushed when writable. Nearby
sessions are transient peer connections and must be reopened after a reboot;
already durable badges are retained. Reboot verification still checks signed
health, new uptime, and unchanged art. It permits only a one-scout difference
when a known legacy dungeon phase might have naturally resolved, and unchanged
population otherwise; this is not exact roster digest or running-image
attestation.

If a device already runs the prior milestone 2 image, its old firmware-side
busy guard cannot be removed remotely mid-activity; that device must first
reach an eligible state. Do not bypass the release route. The revised image
does not have that restriction. Confirm actual version/behavior separately.
Test recovery and a signed authorized update during both devices' real rescue
events before declaring physical acceptance. No release is implied by the
source change.
