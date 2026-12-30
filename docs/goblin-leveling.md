# Goblin leveling

Dungeon rescues and merchant recruits begin as base goblins, using the Orc
sprite. The legacy Tribe screen offers four training choices. Each selected
goblin trains for 60 seconds, independently of the others, then adopts the
corresponding sprite. Training survives reboot through the `train1` record.
Missing goblins retain their pending training until rescued.

| Archetype | Sprite |
| --- | --- |
| Base | Orc |
| Warrior / Melee | Soldier |
| Ranger / Ranged | Archer |
| Mage / Magic | Wizard |
| Rogue / Stealth | Swordsman |

The one-time migration keeps the first 15 present rescued scouts in stable
slot order alongside the chief. Missing slots remain recoverable. Subsequent
rescues can increase the head count beyond 16. Legacy migration waits for a
safe home phase and keeps the original save in `prelevel`.

For already activated saves, the same one-time reduction runs when activities,
patrols and encounters are idle. The immutable archive stays unchanged.
Appointed rescued leaders return to base status, while the chief, collective
recruits, earned general practice and world records remain. Individual
specializations use the existing mentoring and role-confirmation flow.
The new GVCZ record stores the retained slot mask and migration flag.

The King canary shares this game logic. LCD-2 display, touch and save continuity
still require physical acceptance after signed OTA verification.
