# 124 — Power-ups act on the world: fireballs melt, the cape cuts

Phase: 5b · Depends on: 029 · Branch: ow/124-powerups-on-world (from ow/int-1221b) · Status: todo · Owner: Qwen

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
