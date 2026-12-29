# Epic 0 — art inventory and shopping list
Baseline: main `239bf4440bc4f3dc40060ec58307535bca4d7add`, 2026-12-27. Sanitized inventory combining source inspection, the read-only private manifest audit and local source previews. Physical displays and license documents remain unverified. Do not purchase a pack solely on a referenced name.

## Confirmed owned source packs
The owner confirmed [Zerie Tiny RPG Character Asset Pack 01](https://zerie.itch.io/tiny-rpg-character-asset-pack), [Pack 02](https://zerie.itch.io/tiny-rpg-character-asset-pack-02), and [MutterPixel Goblin Camp](https://mutterpixel-studio.itch.io/goblin-camp-pixel-art-asset-pack). Existing character art includes Goblin recolors. Published pack listings do not prove the exact version or private modified frames present on M920.

## What the project already references
| Asset family | Evidence in source | Coverage / reuse |
| --- | --- | --- |
| Goblin Camp environment | `firmware/cyd/bake_camp.py`, `include/goblin_tiles.h`, `include/camp_scene.h` | MutterPixel Studio goblin_camp; 26 indexed tiles/strips, 140,302-byte compiled data. 32px grass/mud/rock tiles, 64px fence/barrel/banner/weapon rack/etc., three 128px tents, drying rack, mushroom basket, totem, war drum, nine-frame cooking pot. Camp already adds scenery based on population, and has environmental tint/season logic. Reuse. |
| Existing leader art | `bake_tiny_rpg_roster.py`; `animation_pack.py`; `check_local_release.py` | Tiny RPG / Goblin Edition source references: Archer (slot 0/Ant), Greatsword Skeleton (slot 1/Cat), Elite Orc and Priest; idle, walk and attack baking. Two active leader still/animation sets (37×29 and 62×48, 15 frames each); legacy source sheets use 100×100 cells. Separate oversized attack strips for Ant/Cat. Verify recognizable existing chief choices; not four proven matching Goblin silhouettes. |
| Recruit roster | `include/local_catalog.inc`; `bake_walkers.py`; `bake_scout_attacks.py`; `animation_pack.py` | 18 existing class IDs: Archer, Orc, Soldier, Swordsman, Skeleton, Priest, Lancer, Skeleton Archer, Wizard, Armored Axeman, Knight, Armored Orc, Greatsword Skeleton, Armored Skeleton, Elite Orc, Knight Templar, Necromancer, Orc Rider. Walking clips crop to 36×38; attack/hurt clips are per-class row-encoded; 11 block/summon/heal special clips plus existing projectile/pair/solo renderer helpers. Excellent reuse candidates; verify the existing Swordsman and Skeleton Goblin recolors for Stealth, body/direction/feet compatibility and required frames. |
| Dungeon enemies | `include/local_catalog.inc`; `tests/check_local_release.py` | 65 encounter slots (13 floors × 5) reusing 15 distinct catalog enemy names (Minotaur, Warlock, several demons/knights/demonesses, Blood Monster, Eyeball Monster, Flame Golem, Ghostfire) plus Hellbat, Hellhound and Lava Slime journey enemies. The audited set contains 20 enemy variants and 15 dungeon encounters. The catalog has 65 encounter slots, which is a separate count. Attack cells 100×100 RGB565, 1–16 frames. Reuse existing encounters before acquiring monsters. |
| Backdrops / encounter rooms | `platformio.ini`, `tests/check_local_release.py`, `include/camp_card.h` | 320×180 RGB565 room and journey floor backgrounds; embedded camp/dungeon backdrop and KayKit camp reference. Actual files private. Full panel is 320×240 landscape. |
| Art transport / optimization | `art_pack.py`, `include/art_pack.h`, `include/encounter_packs.h` | RGB565 with 0xf81f transparency convention, scanline renderer, SD art banking/rollback, SHA-256 validation, GVA1 70 slots and 32 MiB cap, ANI1 animation data, 65 encounter pack slots. Do not change stable IDs or asset format without versioning. |

The private builder requires exactly nine named firmware inputs (see `scripts/goblin-lcd2/deploy.py::PRIVATE_FILES`): four binary/backdrop data files and five generated sprite/animation headers. The SD manifest includes dungeon, leader and enemy assets. The private bundle is excluded from Git and cloud build input. The read-only manifest audit confirmed nine firmware inputs and 282 card files. All 291 hashes validated, with no missing or extra card files. The card includes 140 correctly sized PNG/RGB565 pairs and two other files. The audit confirmed 18 recruit classes with idle, walk and attack, four leader variants, 20 enemy variants and 15 dungeon encounters. These are asset counts, not counts of purchases. Keep private assets, paths, hashes, secrets and binaries outside Git.

## What to look for — priority order
| Priority / epic | Needed | Reuse or new? |
| --- | --- | --- |
| P0 / 1–2 | Cohesive Goblin sprites matching current style: armored Melee, bow Ranged, agile Stealth, staff Magic. Preserve the existing chosen Chieftains where possible. Idle/walk/attack/cast/ranged shot/hurt (and retreat or rest), common feet anchor and consistent direction/mirroring. | Reuse existing roster. Owner approved Swordsman as the first-choice Stealth sprite (agile skirmisher), with Skeleton recolor as fallback if it reads better at runtime. Crossed daggers remain the role icon; the sprite need not wield two daggers. Verify both private recolors and compare with armored Melee at 320×240; no new Stealth purchase required unless reuse fails. |
| P0 / 1 | Chieftain-only crown/headpiece, upgraded armor/weapon silhouettes, finite visual milestone overlays, victory/promote/celebration. The chief must remain visually their own archetype. | Source includes Elite Orc and other armor variants; validate fit before buying. Small overlays or original modular art may suffice. |
| P1 / 2–3 | Cohesive entourage Goblins: recognizable melee, bow, agile Stealth, staff and untrained; representative number on screen; training, mentoring, idle interactions, resting/bandaged animation. | Reuse recruit clips and existing camp ambient animations first. Need additional poses only where not present. |
| P1 / 3 | Camp progression from tents to huts/palisades/watchtowers, modular bedrolls / shelter / fortification. | Existing tents, fences, camp decorations and lighting are already available by reference. Do not buy a second general camp tileset until missing huts/towers/walls are confirmed. |
| P2 / 4 | Patrol/interception and arrival/reinforcement poses, friendly visitors, treasure/shrine/feast props, day/night refinements. | Reuse existing walks, props, palette tint, campfire and nearby encounter renderer. New event-specific objects as needed. |
| P2 / 4 | Child-friendly wolves or other ordinary wildlife if absent; memorable legendary silhouettes (e.g. wyvern, ogre, elemental); matching victory trophy art (skull, axe, crystal, banner). | Many enemies already referenced, so source new distinctive legendary enemies and associated small props only after confirmed gap analysis. Real rival tribes reserved for multiplayer. |
| P2 / UI | Small high-contrast pixel icons: sword, **bow**, **crossed daggers**, staff, crown, shield/readiness, stars, skulls, heart, trophy, back/activity symbols. | Draw original simple UI shapes or reuse licensed matching icons; no need for buying a full UI pack. |

## Technical and licensing checklist
* Source sheets currently use 100×100 frame cells, not necessarily tiny 16×16 tiles. At runtime they are cropped/downscaled (e.g. 36×38 recruits) for 320×240 display. Prefer transparent PNG strips, nearest-neighbor pixel art, same view and scale, consistent feet anchor, all necessary poses; preview on actual display before selecting a final sheet. Do not assume the existing source art is 16×16.
* Reuse the current render/bake path and assets in authorized local inputs; add original or properly licensed placeholder-only fixtures for cloud tests. Never upload proprietary inputs or derived production firmware outside approved private M920 storage. Do not redistribute purchased art to Git; confirm each pack's modification, device distribution, and license terms.
* Record asset category/ID, source/licensor and product page, license and permissible private use, frame size/count/directions/actions, palette/alpha and expected output size. Track status available/reuse/needs new/unknown. For licensed art, only a sanitized non-sensitive summary goes into Git. 
* Performance target: preserve scanline rendering; measure image size against existing 0x1e0000 app slots (1,966,080 bytes), heap/PSRAM and animation frame time. Avoid loading full backgrounds or large sprite collections unnecessarily.
* No new art purchased or generated during this source audit. Physical readability and license-document verification remain open.

**Shopping recommendation:** reuse the existing Swordsman/Skeleton candidates for Stealth; prioritize modular Chieftain headgear and any missing progression or untrained poses after visual review. A dedicated dual-dagger sprite is optional, not a blocker. Hold off on buying environment or large monster packs until we verify the substantial existing library on the M920.

## Source clip and readability audit

Local source inspection covered all 18 recruit classes in the Goblin Edition. PNG frame cells are 100×100. The inspected idle, walk, attack and hurt sheets had heights of 100 and widths divisible by 100, with no missing action categories.

| Action | Sheets inspected | Sheet widths in pixels |
| --- | --- | --- |
| Idle | 18 | 600 |
| Walk | 20 | 600, 800, 900 |
| Attack | 44 | 600, 700, 800, 900, 1000, 1100, 1200, 1500 |
| Hurt | 18 | 400, 500 |

Counts include alternate clips where present. The firmware uses 36×38 walk canvases and separate 100×100 attack cells with foot anchors. Dungeon scout render widths are 46 pixels, or 40 for larger parties. The source dimensions do not establish that every frame fits the walk crop or that every special action is available for a new role.

Private 320×240 source previews compared Swordsman, Skeleton and armored Knight at the 46/36 source scale, using walk foot anchors and samples from idle, walk, both attacks and hurt. Swordsman has a clear weapon and helmet but its armored silhouette is closer to Knight. Skeleton has a smaller green silhouette and less armor, with a low profile that may be harder to see in a crowd. Keep Swordsman as the approved first candidate and Skeleton as the fallback. Crossed daggers remain the role icon. These are source previews against a plain background. Check motion, crowd readability, mirroring, foot alignment and the 40-pixel scale on both physical displays before final selection. No preview art is included here.

## License-document verification

The owner confirmed ownership and authorized modification and embedding of owned art on personal devices. This establishes the scope of the requested use. The local Tiny RPG archives inspected did not contain a license document in the checked document types. The included preview page did not provide license terms. The original purchase terms and the Goblin Camp archive's license or README still need separate verification. Record the applicable permissions privately before any wider distribution. No license terms are inferred from the manifest or preview.

## Remaining art gaps

* Confirm Stealth readability on both devices and in crowded formations.
* Verify Chieftain headgear, role silhouettes and progression overlays against existing clips. Create only the missing pieces.
* Check untrained, mentoring and recovery poses, and camp huts, palisades and watchtowers against the existing library before commissioning additions.
* Check event props, wildlife, distinctive legendary enemies and trophies when their epics need them. Existing enemy variants and camp props cover the baseline.
* Verify license documents separately. No new pack purchase is recommended from this audit alone.

## Epic 1.5 source addition

Original lightweight pixel accessories (clasp, shoulder armor, jeweled
crown and gold accents) now layer over the existing leader art using the
resting feet and torso anchor, plus a bounded search for the current
frame's head. No proprietary art files, replaced leader sheets or asset-ID
changes. The shared native render tests cover moving original fixture
sprites at multiple scales, edge clipping, and representative scenes for
both seats. The private production cache is not available in public
scratch: check actual fit on both leaders, across full idle/attack poses,
normal and night camp, before final visual acceptance. If real poses expose
incorrect crown/armor alignment, tune the anchor or commission only the
missing modular piece. No new purchase implied.
