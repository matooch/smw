# 124 — Power-ups act on the world: fireballs melt, the cape cuts

Phase: 5b · Depends on: 029 · Branch: ow/124-powerups-on-world (from ow/int-1221b) · Status: done · Owner: Qwen

The owner wants the fire flower and the cape to change the world, not only hit enemies (`docs/open-world/TOOLS.md`).

## Today
- The fireball is SMW's own extended sprite. `src/ow_enemy.c` already hooks its enemy hits (`OwEnemyFireballHit`)
  and explains where in `src/smw_02.c` the fireball code runs (CRLF file: keep CRLF).
- World tiles are set with `OwSetTile(x, y, map16)` (`src/ow_edit.h`), which records an edit (saved, rolled back).

## Steps
1. **Fireball.**
   - Each frame a player fireball exists, look at the world tile under its centre (and the tile it's about to hit).
   - If that tile is SNOW or ICE (item ids 8 and 9; get the map16 from `OwItem`), turn it into air with
     `OwSetTile`, and remove the fireball as if it hit a wall.
   - Use a small hook function in a new or existing `ow_*.c` file, called from one line in the fireball code.
2. **Cape.**
   - During a cape spin, tiles in front of and beside Mario (1 tile each side) that are decor plants or grass tufts
     (`OwDecorate`'s plant tiles) become air.
   - Never real blocks.
3. Integer only. Everything goes through `OwSetTile`, so it's saved and rolled back.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame shows a gap melted into snow or ice by fireballs (use `SMW_OW_GIVE=1` and `SMW_OW_EQUIP` for the
      flower, and a seed or `SMW_OW_X0` with snow). Viewed, never committed.
- [ ] Self-check walk with the flower equipped: 0 mismatches.

## Done (Qwen via the runner, 2026-12-22, second try)
- 364363f: `OwFireballWorld` (`src/ow_power.c`), with a single hook line in `smw_02.c` (CRLF kept).
- 50b2405: fireball script 17.

## Review (Claude, 2026-12-22; merged into int-1222 as d6f70d6, script 17 → 23)
**Accept, fireball half.**
- **My run:** `SMW_OW_X0=0 SMW_OW_SCRIPT=17 SMW_OW_GIVE=1 SMW_OW_EQUIP=18 SMW_OW_LOG=1 SMW_OW_SELFCHECK=1`, seed 1:
  - 49 "ow melt" lines and 0 mismatches. The melts go through `OwSetTile`, so they're saved and rolled back.
  - A frame shows fire Mario at a snow field.
- **Cape skipped, with a good reason:** the decor plants (`OwDecorate`) are never stored as world tiles or drawn
  (ticket 078 is still "later"), so the cape has nothing to cut. This moves to follow-ups, after 078.
- **Merge clash:** script 17 is also 112's talk script. Renumber this one to 23 when merging into `ow/int-1222`.
- **Not run:** online.
