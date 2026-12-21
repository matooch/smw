# 104 — Draw the world beyond the window (zoom and wide views)

Phase: camera · Depends on: 103, 091 · Branch: ow/104-render-beyond-window · Status: todo · Owner: Sonnet

## Goal
When a view shows more than the 27-row window (zoom out, 21:9), the extra rows are drawn from the world (`OwWorldTile`,
generation plus edits) instead of a repeated backdrop. Render only: nothing in `g_ram`, the snapshot or the hash
changes.

## Spec
- The layer-1 callback (`wideForegroundTile`, or path B's run callback) resolves world rows outside the window
  through `OwWorldTile`, with a small render-side cache.
- Above world row 0 is sky. Below row 511 is never visible, because the camera clamps there.
- Folds in ticket 095 (world edge).

## Acceptance
- [ ] At 50% zoom underground, the rows above and below the window show real terrain, with no repeat band. Frames
      are viewed locally.
- [ ] With zoom off, the picture is byte-identical. Self-check: 0 mismatches at 50%.
