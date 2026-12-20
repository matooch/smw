# 046 — Autotiled ground in the game

Phase: 3b · Depends on: 044, 045 (note S6) · Branch: ow/046-autotile-game · Status: todo

## Goal
Grass and dirt in the world are drawn with SMW's own ground pieces, chosen from their neighbours. This gives grass
tops, corner caps, wall edges and fill, as in the original levels. Pieces update whenever a block next to them is dug
or placed, and they are solid on every side.

## Context
- Read `docs/open-world/spikes/S6-ground-pieces.md` first: the piece numbers, the collision hook and the rules
  below. The throwaway experiment is on branch `ow/045-spike-ground` (`src/ow_level.c` `SMW_OW_AUTOTILE`,
  `src/lm.c`). Read it, but write the real code cleanly.
- `OwAutotile(neighbours)` comes from ticket 044 (`src/ow_autotile.h`).
- **Window load and edits.** The window load is `OwLoadWindow` (`src/ow_level.c`), with `OwTileToMap16` /
  `OwMap16ToTile`. Every dig and place goes through `OwSetTile` (find it); it writes the level table and the edit
  store.
- **Delete stale saves between test runs** (`saves/ow_*.sav` in the run folder): they restore an old position.

## Files
- edit: `src/ow_level.c/.h`, `src/lm.c` (only `LmHook_ModifyMap16IDForSpecialBlocks`; CRLF, keep it),
  `src/ow_edit.c` (only if `OwSetTile` lives there), `tests/` (a test for the piece table if it is pure)
- do not touch: everything else

## Spec
- **Piece table.** fill `0x03F`, top `0x100`, top-left `0x145`, top-right `0x148`, left `0x14B`, right `0x14C`,
  bottom `0x14E`, inner top-left `0x14D`, inner top-right `0x14F` (check these two by frame dump, and say what you
  saw), bottom-left → left, bottom-right → right, single → top.
- **Same kind.** Grass and dirt join each other. Air, stone and anything else do not. Outside the window counts as
  joined, so no edge appears at the window boundary.
- **`OwTileToMap16` at load.** Grass and dirt get the piece for their neighbours. Stone stays `0x130`.
- **`OwMap16ToTile`.** The top, top-left, top-right and single pieces read as grass; the other ground pieces read as
  dirt. Keep stone and air as they are.
- **Edits.** After any tile change at (x, y), re-pick the pieces of the 3x3 around it. Write only the level table:
  the edit store keeps the tile ids, not the looks. The level table is in the rollback state, so this rolls back.
- **Redraw.** The changed tiles must be redrawn on screen, the way a dig is drawn today. Find how `OwSetTile` gets
  a tile onto the screen and do the same for the neighbours.
- **Collision.** In `LmHook_ModifyMap16IDForSpecialBlocks`, when `g_ow.active` and the tile is one of the pieces,
  make it act as `0x130`, as in the spike.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] Frame dumps for seeds 77 and 1234 at frame 80 show the grass tops, corners and walls. Give the PNG paths.
- [ ] A dig script (`SMW_OW_SCRIPT=1`) frame shows the edges updated around the hole.
- [ ] Mario stands on and is blocked by every piece: the dig and walk scripts behave as before. Compare the dig
      count, and the final position with `SMW_OW_LOG`.
- [ ] `SMW_OW_SELFCHECK=1` with the dig script prints only "ok" lines. An online two-instance run (scripts 8/9) for
      60 s has no "diverged".

## Out of scope
- Other biomes' tilesets.
- Slopes.
- Stone and ore edges.

## Review (Claude, 2026-12-20)
Qwen (02c8f59), committed on the retry before the time limit. Verdict: **accept.** I discarded its uncommitted TEMP grid and script-14 debug code.
- Ground now draws with SMW's own pieces: grass tops with dark edges, top corners, side walls, fill, and the bottom band over stone. The pieces collide as cement through the `lm.c` remap.
- Edits re-tile their 3×3 neighbourhood, and grass/dirt is read back from the piece (top pieces read as grass).
- Frames viewed: seeds 1234 and 77 look like SMW ground, and a dug step re-tiled its walls.
- No spurious edits: 0 saved edits after loading three seeds.
- Self-check walk: 8 ok, 0 mismatches, hole dug. Online scripts 8/9 to frame 2,400: no divergence. `make test` ×10.
- **Not verified:** the inner-corner pieces 0x14D/0x14F (no inner corners appeared in these frames).
- **Merge note:** this chain (044→046) starts from feat/open-world, not the 036→042 chain. Both edit `ow_edit.c` and `ow_level.c` (registry map16 vs pieces), so expect a hand merge when the two chains are joined.
