# GoblinPet architecture

**Active architecture:** two Waveshare LCD-2 ESP32-S3 devices, Ant and Cat. Each runs the complete Goblin Village game, display rendering and persistent tribe saves locally. Networking supports OTA maintenance and nearby/device networking, not a central game server.

The original Raspberry Pi Goblin Camp host and dashboard design was retired. Its specification and planning history are preserved under `docs/legacy-goblin-camp/` for reference **only**. Code in `firmware/cyd/` and the shipped Cat/Ant device behavior are the source of truth.

The firmware has independent Cat and Ant build profiles (`camp-s3-cat` and `camp-s3-ant`), stable device-specific Wi-Fi/OTA names and tribe namespaces, and a signed maintenance/status interface. Deployment preflight authenticates the configured device seat and LAN MAC and preserves saves/art across updates.

The dungeon graphics now use a visually free-moving swarm renderer. This is a **presentation change** over existing game logic, not a new independent health system, grid strategy mode or extra character-naming system.

During combat, opaque leader and boss pixels are protected when the scout layer is composited. Normal dungeon combat places the leader to the left of the boss with room for the attack animation. Travel retains the existing layout. Rescue retains its larger enemy layout.

Normal dungeon combat displays up to 24 scouts in a moving, depth-sorted swarm. Melee presses the boss, ranged and caster scouts stay behind the front line, and the Swordsman visual candidate approaches the rear and faces back toward the boss. Existing class IDs determine these visual roles. When the party exceeds the display limit, the visible selection includes each present role where possible. The full roster and party count remain intact. Travel and rescue retain their existing formation behavior.

Leader and boss pixels are restored after normal-combat attack effects as well as scouts. The leader also stays in the foreground during outbound, return and rescue travel. Each scanline is restored while the other still holds its original protected pixels. The role mapping is visual and does not assign permanent archetypes or change saves or combat outcomes.

The M920 has two roles only: it hosts the **separate** private GitHub Actions runner used for builds and serves the local LAN route for authenticated OTA transfer. It does not host gameplay, adventures or saves.

Epic 1 adds a staged, host-testable [Chieftain training core](epic-1-chieftain.md) to both LCD-2 compile profiles. It binds a separate checksummed progress record to the verified, immutable GVS3 migration archive and seat. No firmware caller activates it yet; live saves, identity, provisioning, danger, controls and combat remain unchanged. The activation journal, NVS adapter and clock trust policy are future milestones.
