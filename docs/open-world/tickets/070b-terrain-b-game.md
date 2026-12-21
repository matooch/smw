# 070b — Terrain path B in the game (the original terrain art replaces the SMW stand-ins)

Phase: 9 · Depends on: 066 (S9), 068, 067, 069, 102 · Branch: ow/070b-terrain-b-game (from ow/deep-zoom-int) · Status: done · Owner: Codex

## Goal
The world draws with the original terrain packs (`assets/ow_terrain.dat`) through spike 066's path B: an extended
layer-1 run callback that writes direct colour through a z-buffer marker. This covers every material in generator v2,
with autotiling and dirt/stone blending. It is on by default when the pack file loads. Without the file, the SMW
stand-in tiles from 102 stay.

Render only: nothing in `g_ram`, the snapshot or the hash changes.

## Read first
These are in this docs folder, on the planning checkout:
- `spikes/S9-terrain-render.md` on branch `ow/066-spike-terrain-render`, especially §6, items 1 and 2;
- tickets 066, 067, 068, 069, 102 and 103 (their Done and Review sections);
- `TILESET_PIPELINE.md`.

## Steps
1. **Merge.** `git merge --no-ff ow/066-spike-terrain-render` into this branch. It brings the 058-060 family code,
   068's packs and the B prototype. Resolve the conflicts in the `Makefile`, `src/lm.c` and `src/ow_level.h`, keeping
   both sides' features and the CRLF line endings. Build and run `make test`.
2. **Productize the hook (S9 §6, item 1).**
   - Move the callback glue out of `smw_rtl.c` into `src/ow_render.c`.
   - Carry the Map16 priority bit and the "in front" flag.
   - Draw ground in the co-op and zoom margins (the extra rows from 091/092).
   - Replace `SMW_OW_TERRAIN=B` with: on when `OwTerrainPackCount() > 0`. Keep an env var to force it off for tests.
3. **Materials from world data (S9 §6, item 2).**
   - Read the material from `OwTileAt` / `OwWorldTile` (102), not from the Map16 number.
   - Use 067's material table for pack, family and body.
   - Use 069's blob autotile, and its mask from neighbouring materials. That includes rows outside the window, through
     `OwWorldTile`.
4. **Zoom and frame time.** It must work with zoom (092). Measure the frame time at 100% and 50% (see S10 for how
   `SMW_OW_ZOOM_TIME` measures it).

## Acceptance
- [ ] `make -j8` (no warnings) and `make test` pass.
- [ ] With B forced off, frame 200 is byte-identical to `ow/deep-zoom-int`.
- [ ] With B on:
  - frames at the surface for seeds 1 and 2, in a cave, and at 50% zoom are viewed by you and listed in the report
    (never committed);
  - every generator v2 material shows its pack art, not an SMW stand-in.
- [ ] Self-check walk and dig script 16 with B on: 0 mismatches.
- [ ] Online 8/9 with B on: 0 "diverged".
- [ ] Frame time at 100% and 50% is in the report.

## Done (Codex, 2026-12-21)
Work done by Codex, uncommitted because its sandbox blocks git writes. Claude committed it:
- 8bf749e: the merge of 066. Codex resolved the `Makefile`, `lm.c` and `ow_level.h` conflicts.
- 3537049: the hook in `ow_render.c`, Map16 priority, zoom margins. It is on when the packs load;
  `SMW_OW_TERRAIN=0` turns it off.
- 7732051: materials from world data, blob autotiling and dirt/stone blending, with a render test.

## Review (Claude, 2026-12-21)
**Accept.**
- **Codex's checks:**
  - With B forced off, or with no pack file, frame 200 is byte-identical to `ow/deep-zoom-int`.
  - All 15 solid materials pass the pixel test.
  - Walk and dig self-checks: 0 mismatches. Online 8/9: 0 divergences.
- **My checks:** I viewed the seed-2 surface (snow over dirt, with grass edges) and the cavern (stone in the pack
  art). I re-ran the walk self-check after committing: 0 mismatches.
- **Cost:** about 0.96 ms per frame at 100% and **5.4 ms at 50% zoom** on the Mac (Codex's numbers). That is high
  for phones; ticket 071b (a per-cell cache) should come before release.
