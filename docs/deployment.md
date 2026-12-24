# GoblinPet deployment and cutover runbook

## Scope and release contract

This is the **device-side** GoblinPet project. Ant and Cat run their own game and saves. The M920 is only a **trusted build/deployment runner**, not a game server.

- **Trunk based:** PRs target `main`; `.github/workflows/deploy.yml` triggers on every `push` to `main` (and supports manual reruns).
- The exact triggering GoblinPet commit is built and deployed, with no source SHA input and no CYD source clone.
- **One approval for the pair** is required by design; an unconfigured approval gate must **fail closed**.
- Both devices are preflighted for authenticated identity, idle game state, healthy saves/OTA, and LAN MAC before the first upload. Then Ant and Cat are each uploaded and verified.
- No canary rollout, automatic rollback or atomic pair update is implemented. A failure after the first upload can leave a partial pair.
- Private artwork, signed device credentials, generated firmware images and private diagnostic receipts stay on the M920; never upload them to GitHub artifacts.

**GitHub private-repository limitation:** GitHub's documentation states that Required Reviewers for environments are available in **public** repositories on Free/Pro/Team, and not in private repositories on those plans. Private environments and secrets themselves also require an eligible plan. **Do not set `GOBLIN_LCD2_GATE_CONFIGURED=yes` unless one actual protected reviewer gate is available and tested in this new repository.** With the repository currently private, an Enterprise tier or a different explicit manual approval mechanism may be necessary. The workflow otherwise fails before flashing.

## One-time migration setup (manual repository/account configuration)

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

### 3. Configure a real, protected deployment gate

In **GoblinPet → Settings → Environments**, configure `goblin-lcd2-ota`:

- Restrict deployments to `main`.
- Configure **Required reviewers** with the project's intended single approval, *if supported by the repository's GitHub plan/visibility*. Test that a job actually **waits** for approval before exposing secrets or running.
- **Only after** the gate is verified, add environment secrets `GOBLIN_ANT_IP`, `GOBLIN_CAT_IP`, `GOBLIN_ANT_MAC`, `GOBLIN_CAT_MAC`, `GOBLIN_ANT_OTA_KEY` and `GOBLIN_CAT_OTA_KEY` using their existing values from the old M920 environment.
- Set `GOBLIN_LCD2_GATE_CONFIGURED` to `yes` **only after** independent verification of protected approval and branch policy.

The workflow has no fallback to repository-level unprotected secrets. **If your private repo does not offer environment reviewers, leave the sentinel absent. Do not bypass the approval requirement to make a run green.** Choose a protected public repository, an eligible Enterprise plan, or a deliberately implemented external approval mechanism before cutting over.

### 4. Pull-request and main workflows

`ci.yml` runs basic tests on GitHub-hosted runners for PRs. It **does not** receive or recreate the licensed private build bundle. A passing PR check is **not** evidence that full embedded firmware compiled.

On merge, `deploy.yml` automatically queues one environment-protected M920 job. Once approved, `scripts/goblin-lcd2/run.sh deploy`:

1. Tests its own deployment logic and checks the triggering commit.
2. Archives the exact **GoblinPet main commit** into isolated private work storage.
3. Compiles and validates both LCD-2 OTA images, card art inventory and console tests.
4. Authenticates both devices, checks LAN identity and that both are idle and healthy.
5. Refuses deployment if `main` advanced while the job was queued or building.
6. Uploads Ant then Cat and verifies a signed reboot and preserved tribe/art state.

Private logs are stored at `~/.local/share/goblin-lcd2/build-log.*`, `ota-ant-*.log`, `ota-cat-*.log`, and `deployment-*.json`. The public logs intentionally omit credentials, LAN details and private asset contents.

### 5. Cutover

1. Keep the old manual OTA workflow in `homelab-m920` intact during migration; it was used to successfully deploy firmware commit `f4b5180...` to both devices on December 24, 2026.
2. Validate the imported firmware and ensure the new private runner, asset access and actual approval mechanism are working.
3. Merge the migration PR; approve the automatically queued deployment once both pets are powered, reachable and at camp.
4. Confirm **both** signed reboot checks, firmware behavior, save integrity, and the chaotic dungeon display on each device.
5. Only then disable the old `homelab-m920` manual Goblin LCD-2 workflow. Keep GitHub run history and the CYD repo as read-only source provenance until complete.

## Known limitations / follow-up work

The current firmware status does **not** cryptographically attest the running Git commit. The pipeline verifies OTA image hashes before upload and signed reboot/state afterward, but does **not** independently read back the running image digest. It will re-upload Ant and Cat on each main release rather than skipping identical firmware. Implement attested firmware version/digest, skip/resume logic and better failure categories before calling the OTA system fully idempotent. Keep Wi-Fi auto-reconnect and external Ant reset access on the backlog.
