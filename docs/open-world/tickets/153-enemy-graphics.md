# 153 — Every enemy's graphics available at once

Phase: 4 · Depends on: 141 · Branch: ow/153-enemy-graphics (from ow/int-1222) · Status: done · Owner: Codex

## Today
SMW loads 4 sprite graphics files per level. The open world runs with one set, so Rex, Monty Mole, Buzzy Beetle, Dry Bones
and Swooper draw as wrong tiles, and 141 removed them from the spawn tables. Biomes, mini-bosses and some bosses need
more enemies than one set can hold.

## Goal
Any normal enemy draws correctly in the open world, whichever others are on screen.

## Steps
1. **Find the cleanest way.** Options: draw open-world sprites' tiles from the right graphics file at render time, by
   sprite id (as `SmwCoopTileGfx` does for extra players), or load files into free sprite tile space. Prefer render only:
   nothing new in g_ram, the snapshot or the hash. Say why you chose it.
2. **Source.** Graphics come from the player's `smw_assets.dat` at run time. Nothing ROM-derived is committed.
3. **Palettes.** Each sprite keeps its own palette row, and the row must hold the right colors in the open world.
4. **Covers** the 5 enemies above, plus Boo, Dry Bones variants, Thwomp, Hammer Bro, Lakitu, Wiggler, Blurp, Rip Van Fish
   and Fishbone. List any that fail, with the reason.
5. **Spawn tables.** Put the 5 back with their old numbers (`git show 9c11a5c:src/ow_spawn.c`), keeping Chuck rare. Restore
   Swooper's ceiling placement.
6. **Zoom, widescreen and up to 4 players' views** draw the same. Measure the cost.

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] A frame of each enemy viewed, including 3 from different graphics files together, at 100% and 50% zoom.
- [ ] Self-check 0 mismatches; online 8/9 to 3,600: 0 diverged. The original campaign's sprites are unchanged.

## Review (Claude, 2026-12-22)
**Accept.** Merged. Render only. Frames viewed; Dry Bones and its bone draw correctly in the root hollow. `make test` passes, self-check 0 mismatches, online 0 diverged on the merged build (0a19c42).
