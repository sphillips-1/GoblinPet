# Epic 0 deployment verification

Read-only verification on 2026-12-28 for [PR #12](https://github.com/sphillips-1/GoblinPet/pull/12), source `d8c03e8e9f19bd16302f0339cd9dbea31922953b`. This report records a point-in-time observation. Recheck the settings and exact SHA at cutover.

## Verified

* PR #12 is open and draft. Main is `239bf4440bc4f3dc40060ec58307535bca4d7add`; its active deploy workflow still has one automatic build-and-deploy job. The proposed split workflow is on the PR branch only.
* [PR checks run 52200747832](https://github.com/sphillips-1/GoblinPet/actions/runs/52200747832) succeeded, including the hardware-free validation and coverage gate. This run did not compile production firmware or run the proposed release jobs.
* GitHub Settings → Environments lists only `goblin-lcd2-ota`. Its seven secret names include the six per-device IP/MAC/key names and the older `GOBLIN_LCD2_GATE_CONFIGURED` sentinel. Values were not read. The environment displays **Protected branches only** and explicitly says no repository branch protection rules exist, so all branches can deploy. This does not satisfy the runbook's main-only requirement. No required reviewer was visible on the environment page.
* Repository Actions variables are empty, so the proposed workflow defaults to manual approval. `goblin-lcd2-release` is absent. Branch protection and rulesets pages show no configured rules or required checks; the rulesets page warns that enforcement on this private repository requires a GitHub Team organization account. Do not assume native reviewers or required-check enforcement are available.
* GitHub lists `goblinpet-m920` idle with self-hosted, Linux, X64, m920 and goblinpet labels. All three proposed private jobs select those labels. The hosted approval job uses ubuntu-latest and depends on build; each device job depends on build and approval, with only its own device secrets. One runner queues the jobs serially. Actual execution of this routing remains untested.
* Read-only SSH on the M920 confirmed runner-user ownership and mode 0700 for the private root and inputs. All 9 allowlisted firmware hashes and all 282 card hashes matched the manifest, with exact card inventory. Docker daemon access, Git, Python, tar, flock and ip were available. The PlatformIO cache directory exists with mode 0700. The filesystem had approximately 53 GiB free. No release store or per-device locks existed yet. No private files, hashes or credentials were exported.
* The homelab-m920 main workflow directory has no `goblin-lcd2-ota.yml`; its main deploy and ESP32 workflow files do not reference GoblinPet or LCD-2. Recheck for any newly introduced overlapping workflow before cutover.

## Unverified

No production build, release dispatch, approval, merge, protection change, secret change or device contact was performed. The private Docker build, both image checks, immutable publication, actual approval behavior, lock contention and retry behavior on the runner remain unverified. Secret values, device identity and physical state were deliberately not tested. Free space alone does not prove capacity for ten bundles plus build working space. The existing PR checks do not establish firmware RAM, flash or frame-time baselines.

## Cutover checklist

1. Obtain owner authorization before changing settings or merging. Verify the existing main workflow and any homelab or other OTA workflow cannot overlap the cutover. Preserve the six device secrets and their existing values. Set `goblin-lcd2-ota` to **Selected branches and tags** with an exact `main` branch rule after authorization, and verify it in Settings. Configure `goblin-lcd2-release` as main-only without device secrets. Do not add a second reviewer gate to the credential environment.
2. Use the default manual mode unless native reviewers are supported and explicitly configured. For manual mode leave `GOBLIN_LCD2_RELEASE_MODE` unset or `manual`; restrict repository dispatch access. For native mode verify actual reviewer protection and approval history on the release environment before setting `environment`. Verify required PR checks can be enforced on the current plan; otherwise require a manual check of the successful PR check before merge.
3. Confirm the private root, manifest and available disk again. Confirm runner online and label match. Review the exact PR head and successful checks. Obtain explicit merge authorization. A merge to main replaces the old workflow; in manual mode the push should build both images and skip approval and both device jobs. Monitor the Actions job summary and verify the exact main SHA and validated private bundle fingerprint. If the build fails, diagnose privately and stop before release.
4. With separate release authorization and both devices safely idle, dispatch the current main with `approve_release` checked and the intended target. The manual path requires the existing same-SHA bundle. Verify one gate and the intended independent device jobs. Native mode requires the recorded reviewer approval instead. Never dispatch an arbitrary SHA or run a production build over SSH.
5. Verify each selected job's signed identity, MAC, idle/save/art checks, upload and signed reboot. Observe physical display, touch and preserved saves separately. On a failed job, use the failed-job retry only while main and the approved bundle fingerprint remain unchanged. A successful peer must not be rerun. Any deliberate offline-device test requires separate authorization.

## Cutover result

PR #12 merged at `a48b79d77bf4fbc57ac8b1bc88ed6f6d1ff578f8`. Both environments were configured with an exact `main` branch rule. The release environment has no secrets and the repository release mode is `manual`. Device secrets were left unchanged.

[Main run 52355056354](https://github.com/sphillips-1/GoblinPet/actions/runs/52355056354) built and validated both private images and published the bundle. The approval and both device jobs were skipped. Read-only SSH confirmed the bundle SHA, all six file hashes and mode 0700 on the release store. No device lock files were created. No release was dispatched or device contacted. Live approval, device routing, signed reboot and physical acceptance remain unverified.

A subsequent main commit requires a new build-only run and a bundle for that exact SHA before an approved manual release.

## Subsequent signed release (PR #19)

Main `d64498acb9fb1fafd3c45b92334d7919b4a17566` [build run 52418223118](https://github.com/sphillips-1/GoblinPet/actions/runs/52418223118) succeeded with approval and both deploy jobs skipped. [Manual release 52418416339](https://github.com/sphillips-1/GoblinPet/actions/runs/52418416339) reused the build and completed approval, Deploy Ant and Deploy Cat successfully. Independent device job logs each report authenticated upload and signed post-reboot checks passed. The signed checks do not independently attest the running image SHA. Physical display/touch/save testing and deliberate offline-peer retry remain separately authorized checks. The Epic 1 audit did not contact the devices or dispatch a release.
