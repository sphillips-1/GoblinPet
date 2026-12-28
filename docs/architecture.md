# GoblinPet architecture

**Active architecture:** two Waveshare LCD-2 ESP32-S3 devices, Ant and Cat. Each runs the complete Goblin Village game, display rendering and persistent tribe saves locally. Networking supports OTA maintenance and nearby/device networking, not a central game server.

The original Raspberry Pi Goblin Camp host and dashboard design was retired. Its specification and planning history are preserved under `docs/legacy-goblin-camp/` for reference **only**. Code in `firmware/cyd/` and the shipped Cat/Ant device behavior are the source of truth.

The firmware has independent Cat and Ant build profiles (`camp-s3-cat` and `camp-s3-ant`), stable device-specific Wi-Fi/OTA names and tribe namespaces, and a signed maintenance/status interface. Deployment preflight authenticates the configured device seat and LAN MAC and preserves saves/art across updates.

The dungeon graphics now use a visually free-moving swarm renderer. This is a **presentation change** over existing game logic, not a new independent health system, grid strategy mode or extra character-naming system.

During combat, opaque leader and boss pixels are protected when the scout layer is composited. Normal dungeon combat places the leader to the left of the boss with room for the attack animation. Travel retains the existing layout. Rescue retains its larger enemy layout.

Normal dungeon combat displays up to eight scouts in spaced positions around the leader and boss. The complete roster and party count remain intact. Travel and rescue retain their existing formation behavior.

The M920 has two roles only: it hosts the **separate** private GitHub Actions runner used for builds and serves the local LAN route for authenticated OTA transfer. It does not host gameplay, adventures or saves.
