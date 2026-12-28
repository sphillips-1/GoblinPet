# Session handoff

## 2026-12-28 · Dungeon special-animation clipping

Based on main `239bf4440bc4f3dc40060ec58307535bca4d7add`. The approved correction passes the LCD display width to the dungeon special-animation renderer. The former default clipped special sprites beyond the midpoint of the 320-pixel row. No save, content, identity, color or scale changes are included.

The synthetic regression covers 40- and 46-pixel scout canvases, both travel directions and the right screen edge. It fails against the original source and passes with the fix. The existing dungeon host test and public deployment and console tests passed.

Both Ant and Cat compiled in an isolated local PlatformIO build using private inputs. The staged card and release-image checks passed. This is local build evidence. No hardware inspection, OTA, or deployment was performed.

Next: review the PR and hosted checks. Physical acceptance should verify special animations on both halves of each display and during return travel. Merging to main triggers automatic OTA, so obtain release authorization before merging.
