# GoblinPet architecture

**Active architecture:** Waveshare LCD-2 ESP32-S3 devices Ant and Cat, plus the separate Waveshare ESP32-S3 Touch LCD 1.46 King. Each runs the game and saves locally. King has a round SPD2010 QSPI display, a separate build profile and its own save namespace. Networking supports OTA maintenance and nearby/device networking, not a central game server. The King is the canary for shared game source revisions. Its signed status and private release receipt are checked before LCD-2 promotion, and Ant and Cat retain their own hardware-specific validation. See [King canary releases](king-canary.md).

The original Raspberry Pi Goblin Camp host and dashboard design was retired. Its specification and planning history are preserved under `docs/legacy-goblin-camp/` for reference **only**. Code in `firmware/cyd/` and the shipped Cat/Ant device behavior are the source of truth.

The firmware has independent Cat and Ant build profiles (`camp-s3-cat` and `camp-s3-ant`), stable device-specific Wi-Fi/OTA names and tribe namespaces, and a signed maintenance/status interface. Deployment preflight authenticates the configured device seat and LAN MAC and preserves saves/art across updates.

The dungeon graphics now use a visually free-moving swarm renderer. This is a **presentation change** over existing game logic, not a new independent health system, grid strategy mode or extra character-naming system.

During combat, opaque leader and boss pixels are protected when the scout layer is composited. Normal dungeon combat places the leader to the left of the boss with room for the attack animation. Travel retains the existing layout. Rescue retains its larger enemy layout.

Normal dungeon combat displays up to 24 scouts in a moving, depth-sorted swarm. Melee presses the boss, ranged and caster scouts stay behind the front line, and the Swordsman visual candidate approaches the rear and faces back toward the boss. Existing class IDs determine these visual roles. When the party exceeds the display limit, the visible selection includes each present role where possible. The full roster and party count remain intact. Travel and rescue retain their existing formation behavior.

Leader and boss pixels are restored after normal-combat attack effects as well as scouts. The leader also stays in the foreground during outbound, return and rescue travel. Each scanline is restored while the other still holds its original protected pixels. The role mapping is visual and does not assign permanent archetypes or change saves or combat outcomes.

The M920 has two roles only: it hosts the **separate** private GitHub Actions runner used for builds and serves the local LAN route for authenticated OTA transfer. It does not host gameplay, adventures or saves.

Epic 1.2 adds a [deliberate migration and personal-training surface](epic-1-chieftain.md)
to both LCD-2 profiles. The same tribe namespace holds a verified GVS3 archive,
an activation journal and separately versioned training record, with strictly
read-only legacy roster/danger after activation. The old game remains playable
until a safe Home handoff is explicitly chosen; post-activation old mutable
dungeon/shop/danger/nearby systems are paused. The sole gameplay loop owns
all writes. A raw NVS adapter distinguishes missing keys from storage errors.
Training relies on monotonic elapsed time and only trusted SNTP-based offline
credit. Authenticated application OTA is permitted regardless of healthy
gameplay activity, with synchronous checkpoint and verified restore. Incomplete
activation or unhealthy storage remains unsafe. Legacy phase checkpoints
are separate from immutable migration provenance; transient peer sessions
reconnect after reboot. No new provisioning, King or server gameplay.

Legacy timed phases now persist elapsed checkpoints on transitions and at
30-second intervals, as well as before authenticated OTA. The versioned
checkpoint is bound to the current save and danger state. Trusted UTC can
recover elapsed time across a restart without counting this boot twice.
Personal training likewise retains its anchor until delayed clock trust can
be evaluated. See [save migration](save-migration.md) for recovery limits.

Epic 1.3 extends the same single-writer training record to GVC2. Mentoring
occupies the chief and all present stable follower slots from the verified
archive, earning a single durable cohort credit that represents each of
those followers. Personal practice and mentoring share a timer, so no
overlap or separate reward transaction is possible. Independent groups are
future milestones; no roster mutation or new activity-specific OTA gate is
introduced. Future mutable rosters must first expand the cohort count to
slot-bound individual progress. Automatic decreasing training durations
and non-numeric star/progress displays are derived, not separate save keys.

Epic 1.4 extends the same activated single-writer record to GVC3 for solo
duels, group warleading and recovery. Both old training formats remain
readable. The combat snapshot freezes the chosen fixed enemy power, player
power and die at start. The checkpoint transition atomically awards durable
combat credit and switches to recovery or idle. Recovery uses the same timer
and occupies the same participants; it does not award again. The original
migration archive, legacy danger and roster remain immutable. The new
combat UI's shared scanline compositor uses the existing free-moving scout
animation/role selection and renders the chief foreground. Original enemy
sprites, health bar trajectories and dice display are visual only, without
separate combat state. See [Epic 1](epic-1-chieftain.md).

Epic 1.5 uses read-only cosmetic derivation from GVC3 leader progression.
The shared `chiefVisual::Sprite` compositor decorates the existing chief
using native pixel overlays in camp, Chief portrait and combat; it does
not replace or regenerate private art. The new Chief panel shares the
native scanline renderer and touch geometry with host fixtures. No
persistent state, roster ID, provisioning or release-path changes.

Epic 2.1 adds confirmed leader roles and stable-slot appointments in GVC4.
Epic 2.2 expands the same `chief1` key to GVC5. Individual progress, four
leader timers and frozen participant masks share one verified atomic record.
The immutable GVS3 archive and activation journal remain unchanged. Each
unappointed present follower belongs to one deterministic entourage.
Appointments and redistribution wait for all activities to finish.
The game loop checkpoints all active timers together, including before
authenticated OTA. See [save migration](save-migration.md) for recovery
and NVS wear limits.

Epic 2.3 extends `chief1` to GVC6 with a combat snapshot for each
lieutenant. Every leader can duel or lead their assigned entourage in battle.
The chosen role and the distinct roles of actual frozen companions affect
player power only. Enemy strength and the single player die remain fixed.
Combat rewards and recovery use the saved outcome across restarts and OTA.
See [save migration](save-migration.md) for the format boundary.

Epic 2.4 adds a read-only Inner Circle camp compositor over the existing
clearing. Leader positions use stable appointed slots and share their motion
anchors with touch hit testing. The chief retains the existing equipped pet
sprite and care gestures. Lieutenants use existing class frames selected by
permanent role, with badges for role and activity. Vacant positions open the
appointment flow. The ordinary scout renderer limits visible actors when
leaders are present and keeps appointed scouts out of its rotation.

The individual leader panel uses the same role art and activity state, with
an animated portrait and large touch controls. Training, mentoring, combat,
recovery and care continue through the existing single-writer game loop.
The camp adds no persistent fields or protocol changes.

Epic 3 derives each warband from the appointed leader's saved practice and
existing stable-slot followers. Ordinary recruits need no individual roster
slots. GVC8 adds three position-bound recruited-leader records for tribes
without eligible legacy followers. Their roles and earned credit persist.
The projection supplies population and base power to the tribal battle flow
and the bounded camp and battle renderers. Camp tiers derive from combined
practice and reuse the existing art bank. See
[Rise of the Tribe](epic-3-rise-of-the-tribe.md).

Tribal combat reserves all four leaders through a fight and any recovery.
The frozen power, die, outcome, remaining time and trusted clock anchor share
the same single-writer record as leader progression. The transition awards
credits atomically. See [save migration](save-migration.md).
