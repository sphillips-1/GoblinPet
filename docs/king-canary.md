# King Goblin canary

King 1.46 is the canary for shared GoblinPet firmware releases. It runs the
King-led local game on the round SPD2010 display. Ant and Cat retain their
LCD-2 images, identities, saves and independent OTA jobs. King acceptance
exercises shared game behavior. LCD-2 compilation, signed preflight and
physical display and touch checks remain necessary.

## Round game layout

The King game uses a 320-pixel logical square sampled onto the 412-pixel
SPD2010 panel. The calibrated 180-degree orientation and three-degree
correction apply to display and touch through the same mapping. The camp
uses the width of the display for the moving scene, a Rowanvale header on
the upper arc, and round-safe action and navigation targets below it.
Secondary screens retain their shared artwork and controls, with each
scanline constrained to the visible circle. Ant and Cat keep their
existing layouts and save paths.

The host King tests cover the circular boundary, sprite storage mapping,
action and navigation bounds, and physical-coordinate reachability.
Hands-on acceptance still requires checking Rowanvale and roaming scouts,
all menu and back targets near the bezel, combat and expedition screens,
the 60-second idle timeout and touch wake, and save continuity after reboot.
Scheduled bedtime and leader naps remain disabled on King.

## Rowanvale SD artwork

The King game reads `/GoblinPet/rowanvale.gka` from a FAT32 microSD card
once at boot. Power off before inserting or removing the card. The reader
uses the board's one-bit SD interface on GPIO 14, 17 and 16, with the
board's SD chip select held high by the expander. It never formats or writes
to the card. Missing, invalid or unreadable artwork uses the built-in
fallback portrait.

The GKA1 file contains six 28×24 RGB565 frames, a fixed geometry header
and a CRC32. To prepare a card from the authorized private Elite Orc header,
run `python firmware/cyd/pack_king_art.py PATH_TO_camp_king_art.h CARD/GoblinPet/rowanvale.gka`.
Keep the private header and generated artwork out of the repository.
The firmware must be updated through the King canary workflow before the
SD artwork can be used. Verify the loaded portrait on the physical display.

King skips scheduled bedtime and leader sleep and wake routines. Its
inactivity timeout uses the same configurable backlight settings as Ant and
Cat, defaulting to 60 seconds and waking on touch. King has no LCD-2 battery
sense input, so the charging clock is unavailable. The physical power switch
remains available.

## Setup

The existing GoblinPet M920 runner and private
`~/.local/share/goblin-lcd2/inputs` bundle are used for the King build.
The isolated builder stages and verifies the existing private input inventory.
The King image and receipt remain under the runner-owned 0700
`~/.local/share/goblin-lcd2/king-goblin` directory. No private artwork,
firmware, logs or credentials are uploaded to GitHub artifacts. The King and
LCD-2 builds share the existing PlatformIO cache lock.

Create the separate `goblin-king-ota` Actions environment with a single
custom deployment branch rule for `main`. Set `KING_OTA_KEY` to the existing
unique King OTA credential, 64 lowercase hexadecimal characters, and
`KING_OTA_MAC` to its verified station MAC. Optionally
set `KING_OTA_HOST` to a private IPv4 address for discovery fallback.
Without it, the runner must already have the King's MAC in its LAN neighbor
table. Keep these in the King
environment and never copy Ant or Cat credentials. Configure required
reviewers where supported and disable administrator bypass where available.
The workflow verifies the branch rule and requires an explicit manual
release selection. If environment policy cannot be verified, release fails.
The runner needs direct LAN access, `ip`, `ping`, Docker, Git, tar and Python 3.

## Release sequence

1. Merge reviewed source to `main`. The LCD-2 workflow builds its own images.
   A push never automatically updates King.
2. Run **GoblinPet King canary** on the same current `main` SHA. Choose
   `build-only` for a private compile without device access. For an approved
   canary update choose `game-update` and approve the King environment if
   configured. The King job verifies the direct LAN MAC, authenticated
   status, healthy save and OTA readiness. The firmware checkpoints before
   accepting an application image and aborts on failure.
3. For the first installation only, choose `legacy-install` and check
   `confirm_legacy_monitor` after verifying King is running the legacy
   monitor, has no game save, and has the matching 16 MB `min_spiffs` layout.
   Historical USB diagnostics identified app0 at `0x10000`, and app1 at
   `0x1f0000`, each of size `0x1e0000`. Verify current
   evidence before confirming. The legacy monitor cannot provide signed
   game status or checkpoint. The workflow requires a direct MAC match and
   password-authenticated ArduinoOTA challenge before sending the app.
   It preserves NVS and the partition table. A durable attempt marker
   prevents an automatic second legacy migration after an uncertain result.
4. The King job verifies signed post-reboot status with the exact source SHA
   and saves the signed status and immutable King bundle fingerprint in a
   private receipt. Inspect the King display and touch behavior separately.
5. Approve the LCD-2 release for the same SHA. Its canary gate verifies the
   approved LCD-2 bundle fingerprint, the King bundle and signed receipt,
   and a fresh authenticated King status reporting that SHA after at least
   two minutes of uptime. Only then may
   the independent Ant and Cat jobs proceed with their own preflight and
   checkpoints. There is no automatic King update or cross-device upload.

The signed source ID and receipt establish the workflow's source and
post-reboot evidence. They do not independently attest the running flash
digest or prove physical display quality. A newer main commit invalidates
the approval and requires a new canary for the new SHA. Documentation-only
changes do not require a King update when the LCD-2 workflow skips promotion.

## Recovery

If a legacy attempt or reboot verification fails, inspect private runner state
and establish what actually booted. Use `game-update` only when signed game
status is healthy. Do not delete the attempt marker or reflash blindly.
Partition changes and recovery require a separately reviewed plan. A failed
canary blocks Ant and Cat promotion. A workflow or GitHub plan limitation
must be resolved before release. No automatic rollback is implemented.
