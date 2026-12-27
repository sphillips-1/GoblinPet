# GoblinPet TODO

## Migration / deployment
- [ ] Register and test a **dedicated GoblinPet repository runner** on the M920 (separate from the existing homelab-m920 runner).
- [ ] Configure `goblin-lcd2-ota` in **this repository** with main-only releases, and environment secrets.
- [ ] Verify the existing private art input bundle and Docker/PlatformIO access under the new runner account.
- [ ] Run full private firmware build from GoblinPet and confirm both Cat and Ant binaries are valid.
- [ ] Merge migration PR only after the required environment and runner are ready; verify automatic push-to-main trigger.
- [ ] Deploy from GoblinPet and perform on-device visual, touch, save and OTA acceptance tests.
- [ ] Disable the old M920 manual Goblin Village OTA workflow **after** the new route is proven. Keep its deployment history.
- [ ] Preserve or migrate relevant filtered Git history from CYD, if desired; source snapshot and provenance are already retained.

## Reliability
- [ ] Implement automatic Wi-Fi reconnect and network recovery on Cat and Ant; Ant previously required a hardware reset.
- [ ] Add firmware build identity reporting (Git main SHA) in signed status for verified idempotent/skipped OTA deployments.
- [ ] Add automatic attested resume/skip logic; independent device attempts and manual single-device retries are implemented.
- [ ] Improve stage-specific, sanitized deployment errors and private runner diagnostics.
- [ ] Add bounded OTA transfer retry strategy that never flashes without full preflight, correct device identity and idle/safe state.
- [ ] Evaluate Cat's weak Wi-Fi signal during OTA (previously roughly -82 dBm).
- [ ] Document/test deliberate rollback to a pinned known-good source revision.

## Hardware / game
- [ ] Redesign Ant's case with a recessed, externally accessible RESET button/pinhole; no disassembly.
- [ ] Visually verify the chaotic auto-battler dungeon scene on both physical LCD-2 devices.
- [ ] Keep the entire game device-side; do not reinstate the obsolete Goblin Camp server.

## Tribal redesign (approved, single-player first)
- [ ] Epic 0 — [foundation](docs/epic-0-foundation.md): cloud build/test, artwork inventory, migration contract and independent release jobs.
- [ ] Epic 1 — Rise of a Chieftain: dedicated/group training, passive indefinite progression, visual growth.
- [ ] Epic 2 — Inner Circle: four permanent martial archetypes and elite specialists; verify legacy eligibility.
- [ ] Epic 3 — Rise of the Tribe: four collective warbands, auto recruitment, group/tribal combat, camp evolution.
- [ ] Epic 4 — A Living World: standing patrol, Readiness, mandatory pending events, dynamic reinforcements, legendary trophies.
- [ ] Single-player acceptance: balance, UI/art polish, physical tests on Ant and Cat and stable save migration.
- [ ] Epic 5 — Rival Tribes (deferred until single-player acceptance; no implementation/UI now).
See [approved design](docs/tribal-redesign.md) and [source-based art inventory](docs/art-inventory.md).
