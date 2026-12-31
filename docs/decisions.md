# Operating decisions

## Retire manual care actions

Remove Pet, Berry and Soup from all game device profiles. Keep their numeric
event IDs reserved for existing care1 records and preserve saved affection.
Retain lift, drop, tilt and automatic sleep without the former care popup.

## King rescue-only recruitment

King starts from the owner-reported zero-recruit state. New followers require
a completed dungeon rescue. Practice improves existing leaders and followers;
it never creates warband population. A lieutenant must be an existing rescued
follower with 25 whole practice-equivalents and a confirmed, unused archetype.
King cannot create a lieutenant through the former recruit shortcut.

The immutable legacy archive remains unchanged. King records new rescue slots
and the rescue checkpoint with the existing training record in GVC13. Ant and
Cat retain their current behavior pending a separate promotion decision.

## Goblin leveling

The 16-person adjustment is a one-time migration of the current roster.
Stable slots and the immutable archive are preserved. Training uses the Orc
baseline and the four existing role sprites. See [Goblin leveling](goblin-leveling.md).

## Epic 1 implementation decisions

* Stage the new personal-training state separately from immutable migration provenance. Require read-only committed migration verification, explicit safe handoff, a seat-bound CRC-protected record and atomic verified reward writes. Never create a missing progress record on a normal boot. No active migration or UI changes until the activation/clock/NVS contract is established. See [Epic 1](epic-1-chieftain.md).
* Count only newly completed training; a 64-bit saturating count avoids wrap. Duration, passive scaling, archetypes and visual tiers are deferred balance/design work, not inferred legacy values.

## Save migration decisions

* Discard spendable legacy gold from the new save after recording provenance. Preserve original bytes in rollback banks and backups.
* Preserve the current chief. Future eligibility requires new progression because legacy scout levels are unavailable. See [save migration](save-migration.md).

| Decision | Reason and consequence |
| --- | --- |
| Use GitHub Actions for releases | Reviewable source and deployment history. PRs target main; main builds one private release, then uses one approval and separate device jobs (draft until cutover). Follow [deployment](deployment.md) for retries; no direct SSH deployment. |
| Keep gameplay device-side | Ant, Cat and King run their own game and saves. M920 is the trusted build/OTA runner. Browser Camp remains outside this repository. See [architecture](architecture.md). |
| Use King as the canary | Promote a shared source revision to Ant or Cat only after signed King status and its private release receipt match that revision. Each LCD-2 device still needs its own build, identity and save checks. See [King canary releases](king-canary.md). |
| Separate source and persistent/private data | A clean checkout must reproduce the build when authorized private inputs are available, without exposing game saves, private artwork, firmware images or credentials. |
| Keep device identities and save/content compatibility stable | Do not change firmware paths, save namespaces or established identifiers without an explicit compatibility plan. Version save, content and protocol independently. |
| Deploy pets in separate jobs, not an atomic update | Supersedes the legacy one-job workflow after cutover. Shared build and approval; each pet independently validates signed identity and safe state. Retry only the failed job using the approved bundle. |
| Treat the dungeon swarm as presentation | [PR #9](https://github.com/sphillips-1/GoblinPet/pull/9) changes movement across travel and combat, not gameplay rules, outcomes or save formats. |
| Use role-aware visual positions in normal dungeon combat | The approved layout replaces rigid rows with moving melee, ranged, caster and flanking Stealth groups. Existing class IDs provide visual proxies until permanent archetypes exist. Protect leader and boss pixels after effects; preserve the full roster and travel/rescue behavior. |

For a new decision, record the constraint, chosen approach, tradeoff and supporting issue or commit. Include discarded alternatives only when there is evidence for them.

## Approved 2026-12-27 target decisions (not yet deployed)
* Single-player first; no new multiplayer until both children's single-player experience is complete and accepted. The four archetypes, one Chieftain, three lieutenants and their warbands are the core. See [tribal redesign](tribal-redesign.md).
* Cloud development and hardware-free validation; licensed private inputs and production builds/releases remain on trusted M920.
* Supersede the current one-job release design only after tested refactor: single release approval, independent Cat/Ant jobs parallel-eligible on the existing runner pool (one runner today), exact original validated artifacts and individual retry. See [Epic 0 gap](epic-0-foundation.md). The draft runbook now documents the implemented split; live main remains on the old workflow until merged.
* Keep device credentials scoped to the existing main-only `goblin-lcd2-ota` environment, not repo secrets or a private credential handoff. One separate `goblin-lcd2-release` approval job; default explicit manual dispatch for private repos without required reviewers, opt-in native review only when actually configured and recorded. Main builds automatically in either mode, but never auto-flashes in manual mode. Approval and retry pin both source SHA and immutable manifest fingerprint. Private files stay on the trusted M920, with 10-bundle / 30-day retention and per-device locks. See [deployment](deployment.md).
* Use the existing PR `checks` job for separate host-code coverage floors: deployment Python 85% lines/65% branches, console Python 80% lines/75% branches, C++ host headers 90% lines, plus individual Python 80% and C++ 65% line floors. Fail on missing tracked coverage. Keep the scope honest and add newly testable headers to it; do not claim full ESP32 or private-art coverage. See [coverage](coverage.md).


## Epic 1.2 implementation decisions (provisional, not deployed)

* Require explicit safe Home handoff before creating the activation marker;
  do not cancel or reward legacy activities in migration. Freeze legacy
  banks and danger after activation; disable legacy mutable gameplay until
  the replacement activities ship. Keep care/friendship/badge data.
* One personal training action of five minutes for this milestone, pending
  balance in milestone 3. No XP numbers, passive stats or equipment claims.
* Prefer a conservative 15-second checkpoint and boot synchronization window
  over frequent NVS commits or assumed powered-off elapsed time. Busy phase
  remains signed telemetry, not a deployment gate; no secret/provisioning changes.

## Activity-tolerant OTA (owner decision, 2026-12-29)

Both devices were reported in rescue events. Do not require an idle camp or
canceled activity to deploy. Keep the approval and authenticated identity/save/
artwork checks. Make a verified game checkpoint at the authenticated app OTA
boundary, resume from the durable state on reboot, and fail closed on unsafe
storage/maintenance. This supersedes the previous idle-game restriction.
# Durable activity recovery

Keep the explicit activation journal, immutable archive and independent
training record. Extend the existing OTA checkpoint rather than introducing
competing live-save banks for legacy gameplay. Periodic checkpoints bound
restart loss when UTC is unavailable. Trusted UTC is reconciled with monotonic
boot time once, and stale bindings never award progress. New activities should
receive stable IDs and atomic phase/reward records when implemented.

## 2026-12-29 — Mentoring and permanent growth

For Epic 1.3, mentor the whole present immutable roster with the existing
chief, not individually selected scouts. GVC2 stores a compact durable
cohort count, exactly equivalent to a separate count for every participating
stable slot while membership is immutable; expansion to individual storage
is required before recruitment or group splitting. Personal and group
activities are mutually exclusive; both use the existing timer and
one-write completion. Initial durations (5/10 minutes), asymptotic training
speed benefits (20% chief, 15% cohort) and square-number star milestones are
provisional implementation balance, not new owner preferences. No
archetype, equipment, combat, multiplayer, or deployment behavior added.

## 2026-12-29 — Duel and warleading

Maintain one exclusive activated activity and one verified record, now
GVC3. Store the roll and both opposing strength snapshots before play,
not a reroll or a mutable simulated enemy level. Aggregate health bars
interpolate toward the frozen result. Award combat quarter-credits with
the phase transition itself, using a small defeat credit and non-skippable
recovery; no roster mutation, permanent loss or separate claim. Keep
cohort war credit alongside mentoring and expand both before later
membership changes. The 1–3 skull strengths, 60/90-second base and
120/180-second recovery timers, reward scaling and bounded power bonuses
are provisional implementation balance; preserve prior growth. Existing
device artwork/identity and free-moving animation stay, with an original
enemy presentation and temporary chief marker. No multiplayer, equipment,
permanent archetype assignment, or release gate changes.

## 2026-12-29 — Chieftain visual milestones (provisional)

Derive a finite cosmetic tier from the existing earned practice-equivalent
count (1, 4, 9, 25 unlocks), independently of the colored star cycle. Reuse
the existing identity, weapon silhouette and generated art; overlay small
original readable accessories, not a new class, equipment inventory, or
save schema. Keep automatic passives progressing beyond the last cosmetic.
The thresholds, colors and shape are implementation choices for owner
approval, not recorded owner preferences. The common native Chief panel
uses large two-column controls and separate Back; the shared hit rectangles
avoid rendering and touch drift. Production-art visual and physical
acceptance are separate.

## 2026-12-29 — Collective warbands

Derive recruits from durable leader practice rather than assigning new
individual save slots. Increasing recruitment thresholds preserve indefinite
progress while the camp and battle scenes show a bounded sample. Keep
legacy identities, roles and earned credit intact. Store the tribal combat
snapshot and its timer alongside existing activity state so a reward and
transition share one verified write. The recruitment curve, camp thresholds,
tribal enemy powers and timers are provisional balance choices.

Allow a vacant lieutenant position to be filled by a recruited leader after
25, 50 or 75 whole Chieftain practice-equivalents, according to position.
This keeps a fresh tribe with no legacy followers able to reach tribal
combat. Persist the three position-bound leaders' roles and credit in GVC8
alongside the existing activity record. Legacy slot identities remain intact.
