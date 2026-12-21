# 103 — Vertical window: walk and dig the full 512-row depth

Phase: 3b · Depends on: 102, S5 (spike 033) · Branch: ow/103-vertical-window · Status: todo · Owner: Sonnet/Claude

## Goal
The 27-row window follows the players up and down through the 512-row world, the way the horizontal re-base (021)
does sideways.

Read `spikes/S5-vertical.md` first. It lists every Y position (file:line), the shift rule, the pit rule and the risks.

## Spec
- **Vertical re-base.** When a player is within 4 rows of the top or bottom of the window, shift by N rows (S5).
  - Every Y position moves by N × 16, as S5 lists: players, all sprite tables, extended, minor, bounce, smoke and
    score sprites, layer 1 and 2 scroll and their mirrors, and camera targets.
  - **The table is not periodic.** Flush the window's edits, move `window_y0`, regenerate all 27 rows with
    `OwLoadWindow`, then redraw VRAM. Don't move rows.
  - It runs inside the simulated frame, so it is deterministic and rolled back.
- **Camera.** Lift SMW's vertical clamp (0xC0) inside the window. Clamp only at world row 0 and row 511.
- **Pit rule.** The player dies only below the world floor, which can't happen because the bottom rows are bedrock.
  Disable the stock pit death in open-world mode, and handle the co-op fixed-height pit check (S5 risks).
- **Spawn and respawn.** These use world Y. The save holds world Y.

## Acceptance
- [ ] A scripted dig straight down from the surface to the bedrock layer, then a climb back up by placing blocks. The
      self-check gives 0 mismatches throughout. Frame dumps at 3 depths are viewed locally.
- [ ] Online 8/9 with one player digging down 100+ rows: no divergence.
- [ ] Save and reload underground puts the player at the same world position.
- [ ] `make test` passes, with unit tests for the shift rule (pure, like `ow_rebase_test.c`).
