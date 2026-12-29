# Epic 0 — foundation (in progress)
Started 2026-12-27 against main `239bf4440bc4f3dc40060ec58307535bca4d7add`. This phase deliberately does not change gameplay, device provisioning, production firmware, or release anything. [Approved redesign](tribal-redesign.md) and [art inventory](art-inventory.md).

## Baseline audit
* `firmware/cyd/platformio.ini`: `camp-s3-ant`, `camp-s3-cat` use ESP32-S3 Arduino, espressif32 6.9.0 and pinned libraries. Local display sets rotation 1; landscape 320×240. Keep King and other legacy targets out of scope.
* Live LOCAL_CAMP path uses `local_camp.h` and `local_tribe.h`: 80-byte little-endian format 1/2 `tribe::Save`, revision, seat, phase, target, 65 stable scout slots (class ID and missing bit), gold, checksum; two NVS banks a/b in `tribe-ant`/`tribe-cat`, checksum/newest and fail-closed guards on unknown versions. `danger1` persists danger events separately; art/encounter pack selections use their own namespaces. Do not confuse archived `character_save.h`/RPG progression with current active save.
* **Migration discrepancy:** current source stores rescued/absent scouts and party progression, not per-Goblin levels, experience or arbitrary names. Existing conversation's max-level eligibility must be translated to an equivalent earned legacy milestone with owner approval. Preserve existing chosen chief, actual roster and stable content IDs. Archive legacy gold/progress rather than silently discard or invent stats; document exact conversion. No reset. Independent one-firmware upgrade per device.
* Existing danger logic can remove scouts/require rescue; new rules require injury/recovery only, no permanent losses. Existing merchant purchases/gold conflict with no-currency design; replace only in later gameplay epics after migration decision. Existing duration uses monotonic millis across live session, with wall-clock in parts of danger; add persistent deadlines and reliable clock handling for new activities. Do not claim real-device timestamp behavior verified.
* `camp_scene.h`, `camp_life.h`, `dungeon_scouts.h`, `camp_card.h` provide existing animated world and continuous swarm; preserve this style. Current art pipeline uses generated private assets (see inventory). `nearby*` exists for legacy neighboring behavior; no new multiplayer development or game server before acceptance.
* GitHub Actions `ci.yml` previously ran public Python/Node only. New cloud validation script expands to host C++ tests. Full embedded builds require private M920 bundle (nine firmware files and card manifest, hashes). Production images are private and must not be uploaded as GitHub artifacts. Cloud runner not yet equipped with licensed files or PlatformIO toolchain; safe public tests work without them. Provide an explicitly marked non-deployable original placeholder asset path later, never bypass production validation. No connection to physical devices needed for public validation.

## Synthetic firmware validation

The [synthetic compile check](../.github/workflows/synthetic-firmware.yml) uses a
GitHub-hosted Linux runner, Python 3.12, PlatformIO Core 6.1.19 and the existing
Espressif32 6.9.0 profiles. It generates original geometric placeholders in a
temporary checkout, compiles Ant and Cat, and discards the images. It has
read-only repository permissions, no credentials, no private inputs and no
artifact upload. The generated headers require a synthetic-only compile flag.
The production M920 build still requires the full private manifest and hashes.

For a repository-linked Codex Cloud environment, select this repository and
install `platformio==6.1.19` in its setup script. Provide Python 3, Node.js,
G++ and gcov for `bash scripts/validate-cloud.sh --coverage <output-dir>`,
with the pinned host coverage dependency from `scripts/requirements-coverage.txt`.
Run `python scripts/validate-synthetic-firmware.py` when public package downloads
are permitted. The compile uses only `camp-s3-ant` and `camp-s3-cat`.
The saved environment list currently has no GoblinPet-linked entry. Environment
creation and repository selection remain to be performed in Codex settings.

## Synthetic firmware validation

The [synthetic compile check](../.github/workflows/synthetic-firmware.yml) uses a
GitHub-hosted Linux runner, Python 3.12, PlatformIO Core 6.1.19 and the existing
Espressif32 6.9.0 profiles. It generates original geometric placeholders in a
temporary checkout, compiles Ant and Cat, and discards the images. It has
read-only repository permissions, no credentials, no private inputs and no
artifact upload. The generated headers require a synthetic-only compile flag.
The production M920 build still requires the full private manifest and hashes.

For a repository-linked Codex Cloud environment, select this repository and
install `platformio==6.1.19` in its setup script. Provide Python 3, Node.js,
G++ and gcov for `bash scripts/validate-cloud.sh --coverage <output-dir>`,
with the pinned host coverage dependency from `scripts/requirements-coverage.txt`.
Run `python scripts/validate-synthetic-firmware.py` when public package downloads
are permitted. The compile uses only `camp-s3-ant` and `camp-s3-cat`.
The saved environment list currently has no GoblinPet-linked entry. Environment
creation and repository selection remain to be performed in Codex settings.

[Linux PR run 52354353705](https://github.com/sphillips-1/GoblinPet/actions/runs/52354353705)
compiled both targets at `dd258cd` with synthetic inputs. Ant used 127,036 bytes
of static RAM and 1,223,317 bytes of flash; Cat used 127,036 and 1,226,801
respectively. These are placeholder-build measurements. Production image size,
runtime memory and frame timing still require separate validation.

## Cloud development validation
Run `bash scripts/validate-cloud.sh` from repo root on Linux with Python 3, Node.js and G++ (C++17). This never initiates deployment. GitHub PR checks use it too. The existing fixture for encounter packs was renamed to avoid conflicting with libc strlcpy; idle-clock test is compiled as static_asserts. Public checks passed in the current cloud scratch environment reconstructed from repository text files:
* Python compileall, 10 deployment helper unit tests, 6 LCD console unit tests, Node console simulation, deployment source isolation.
* Nine host executable C++ tests: anim5_projectiles, art_pack, camp_care, camp_motion, encounter_packs, lift, local_tribe, nearby, wilderness. Idle-clock compile-only test passed.
* Private-art animation fixtures (anim3_solo, anim6_pairs, animation_cache, clearing, danger, dungeon_party, interlude, rescue) are not covered by public checks; they need the generated `.pio/animation_stills.h` / other private assets. Legacy monitoring tests refer to files outside this device repository; out of scope. No full ESP32 firmware build or live testing performed. Confirm actual Codex Cloud repo environment setup and ability to run this command; do not upload private bundle to enable it.

## PR coverage quality gate
The same hardware-free PR check now instruments Python and C++ host code, with separate weighted line/branch floors and per-file line floors. Current cloud baseline: deployment 91.13% lines/70.59% branches, console 85.07% lines/84.78% branches, C++ host headers 94.59% lines. Added synthetic/mocked tests for the deployment boundaries, console HTTP control and animation parser. See [coverage](coverage.md) for scope, thresholds, local command and required check. CI coverage is not embedded firmware coverage.

## Deployment pipeline: build-only cutover complete
The former main workflow used one M920 job with consecutive device attempts. PR #12 replaced it with a shared private build, one gate and independent Ant/Cat jobs with exact SHA and immutable manifest fingerprint binding. The first main run built both images and skipped all device jobs.

The default approval mode for this private repo is a main push that validates/builds only, then an authorized explicit `workflow_dispatch` with `approve_release` selects the current main and target. Native required-reviewer approval after the main build is opt-in through `GOBLIN_LCD2_RELEASE_MODE=environment`; the gate checks real protection rules and review history with read-only Actions access. Keep six existing OTA secrets scoped to `goblin-lcd2-ota` (main only), without additional reviewer gates; `goblin-lcd2-release` is the single approval environment (no OTA secrets). Verify the owner's environment settings and plan before selecting native mode. Manual dispatch is the fallback, not a claim of an independent GitHub reviewer.

M920 holds private published SHA bundles including two validated images, console dependencies and exact uploader helper, private checksummed manifest, max 10 published bundles and 30-day expiry. Atomic publish, no rebuild in device jobs, approval pinned by manifest fingerprint, read/write store lock, independent device locks, and current-main check immediately before transfer. Selected-device credentials and authenticated identity/MAC/idle checks are independent; the other device is never contacted. A failed job retry uses the original approval and bundle or fails closed. One runner queues jobs serially today; shared private filesystem and cross-host locks must be validated before adding runners. See [deployment runbook](deployment.md).

Cloud validation after split: 25 deployment/release tests, six console tests, Node simulation, nine executable C++ tests, compile-time idle clock, deployment isolation and local workflow YAML parsing passed. No actual M920 production build, environment approval or OTA was invoked. Confirm private build, GitHub approval settings, frozen artifact and individual retry against the real runner at approved cutover.

## Exit criteria and remaining tasks
- [x] Capture target design and UI decisions, deferred multiplayer boundary, baseline source review and preliminary asset/reference inventory.
- [x] Reproducible hardware-free tests in cloud; expanded native tests, portability fixture correction, and enforced coverage reporting/quality gate in PR checks.
- [x] Audit the private manifest and local source clip dimensions, and compare Stealth candidates in 320×240 source previews. See [art inventory](art-inventory.md).
- [ ] Verify license documents separately and complete physical Stealth readability checks. The owner authorized modification and embedding of owned art on personal devices.
- [x] Generate non-deployable synthetic fixtures and compile both targets on hosted Linux with the pinned toolchain. Full production build remains M920-only with manifest verification.
- [ ] Select GoblinPet in a saved Codex Cloud environment and verify its setup in a new repository-linked task.
- [x] Design the [save migration contract](save-migration.md) and host fixtures. Owner chose to discard active gold after recording provenance, preserve the current chief and require new progression for future eligibility. Firmware activation and hardware validation remain deferred to the relevant gameplay release.
- [x] Implement split deployment workflow; mocked isolation, stale and frozen-retry checks, approval validation, retention and runner scaling documented.
- [x] Verify M920 private compilation, bundle storage, main-only environments and manual build-only routing. [Cutover evidence](epic-0-deployment-verification.md) records the successful run. Live approved device jobs and physical acceptance remain separately authorized work.
- [ ] Complete device acceptance for the [Cat/Ant performance baseline](performance-baseline.md). Source inspection and synthetic host timing are recorded there. Private compilation and physical measurements are tracked separately.
- [x] Merge the foundation PR with authorization. Continue Epic 1 once remaining foundation prerequisites are agreed.

## Epic 1 readiness (2026-12-28)

The main build and approved manual release of PR #19 passed for both devices with signed post-reboot verification. See the updated [cutover evidence](epic-0-deployment-verification.md) and [Epic 1 audit](epic-1-chieftain.md). Start the isolated Chieftain core without altering live saves. Required main-check enforcement, physical performance/visual/touch/save acceptance, art license/Stealth confirmation and a linked Codex setup remain open; live migration activation also needs the outstanding activity handoff, NVS and clock checks.
