# 065 — (Later) per-view palette and tile copies

Phase: 9 · Depends on: 060, the S4 view pass · Branch: ow/065-per-view-family · Status: later · Owner: Sonnet/Claude

## Goal
S7 option (b) as an extension. When the local player's own camera (the S4 render-only view) sits in a region needing
a fourth family, swap one family row and tile range for that view only, at render time. Both are render-only, so this
never affects the simulation.

## Out of scope for now
Write the spike once the S4 per-player camera exists and 060 is in.

## Pipeline note (Claude, 2026-12-21)
Path B of spike 066 (extended renderer) would remove the 3-look limit and make this ticket unnecessary. Decide after S9.
