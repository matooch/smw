# 104 — Draw the world beyond the window (zoom and wide views)

Phase: camera · Depends on: 103, 091 · Branch: ow/104-render-beyond-window (from ow/deep-zoom-int: 103 + 092 + spike 091) · Status: todo · Owner: Qwen

## Goal
When a view shows more than the 27-row window (zoom out, 21:9), the extra rows are drawn from the world (`OwWorldTile`,
generation plus edits) instead of a repeated backdrop. Render only: nothing in `g_ram`, the snapshot or the hash
changes.

## Spec
- The layer-1 callback (`wideForegroundTile`, or path B's run callback) resolves world rows outside the window
  through `OwWorldTile`, with a small render-side cache.
- Above world row 0 is sky. Below row 511 is never visible, because the camera clamps there.
- Folds in ticket 095 (world edge).

## Where to look
- In `src/smw_rtl.c`, `SmwWideForegroundTile` resolves layer-1 tiles beyond the 256 columns. Spike 091 made it
  resolve world Y against the camera. Rows outside table rows 0..26 currently wrap or repeat. Make them read
  `OwTileAt(world x, table row)`, which falls back to `OwWorldTile` outside the window (102), and map the tile to Map16
  the same way the window load does.
- **Air** outside the window must draw nothing, so the backdrop shows as it does inside the window. That includes
  everything above world row 0.
- **Test zoom:** `SMW_OW_ZOOM=50 SMW_SHOT_FULL=1` (see `spikes/S10-zoom.md` on this branch). Use dig script 16
  (`SMW_OW_GIVE=2 SMW_OW_SCRIPT=16`) to look underground.

## Acceptance
- [ ] At 50% zoom underground, the rows above and below the window show real terrain, with no repeat band. Frames
      are viewed locally.
- [ ] With zoom off, the picture is byte-identical. Self-check: 0 mismatches at 50%.
