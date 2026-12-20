# 033 — Spike S5: vertical positions and a vertical re-base

Phase: 3b · Depends on: — · Branch: ow/033-spike-vertical · Status: todo · Kind: spike (a note, code is throwaway)

## Goal
A note `docs/open-world/spikes/S5-vertical.md` that says what a vertical re-base (shifting the world window up or down
by whole rows, like 021 does sideways) must change, and whether SMW's code tolerates it.

## Context
- Read `docs/open-world/spikes/S2-positions.md` (in this worktree): the list of every X position in RAM and how
  `OwShiftWorld` (`src/ow_shift.c`) shifts them. S5 is the same question for Y.
- The level table is 512 columns x 27 rows (`blocks_map16_table_lo/hi`, index `(x>>4)*0x1B0 + y*16 + (x&15)`).
  The screen is 14 rows tall. Layer 1 Y scroll is `mirror_current_layer1_ypos`.
- The pit check is `PlayerState00_CheckPlayerPitFall` in `src/smw_00.c`.

## Steps
1. List every Y position and Y-dependent value: players (`player_ypos`, contexts), sprites (`spr_ypos_lo/hi`), extended
   / minor / bounce / smoke / score sprites, layer 1/2 Y scroll and their mirrors, camera targets, the "level height"
   values SMW uses to clamp the camera and detect pits. Give file:line for each.
2. Say which shift size makes sense (window 27 rows, screen 14: e.g. shift by 8 rows when a player is within 4 rows of
   the top or bottom), and what happens to the bottom-of-level pit check in a deep world (it must only fire at the
   real world bottom).
3. Optional experiment on this branch: an `OwShiftWorldY(rows)` that moves the tiles and the positions you found, with
   a debug env to trigger it; describe what broke.

## Acceptance
- [ ] The note exists with the list (file:line), the recommended shift rule, the pit rule, and a list of risks.
- [ ] No warnings, `make test` passes (the experiment must not break the build).

## Out of scope
Building the real vertical re-base (a later ticket from this note).

## Review (Claude, 2026-12-20)
Qwen (bbfe514 note, bbdeb70 experiment). Verdict: **accept.** The note (copied to `spikes/S5-vertical.md`) lists every Y position with file:line.
- **Key lesson:** the tile table is not periodic in Y, so a vertical re-base must regenerate the window's rows, not move them. The experiment shows the footing kept until the surface leaves the table, then a pit respawn.
- **Risks flagged:** the co-op pit check fires at a fixed world height, the camera clamp is 0xC0, there is no `window_y0`, `camera_last_screen_vert` is stale, and VRAM must be redrawn on a shift.
- Small error: it says the frame dump was not available (it was).
- The experiment code is throwaway and must not be merged.
