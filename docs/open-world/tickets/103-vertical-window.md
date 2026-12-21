# 103 — Vertical window: walk and dig the full 512-row depth

Phase: 3b · Depends on: 102, S5 (spike 033) · Branch: ow/103-vertical-window · Status: done · Owner: Sonnet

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

## Done (Sonnet, 2026-12-21)
Branch `ow/103-vertical-window`:
- 0311cec: the pure rule `OwRebaseRows`, with a ping-pong sweep test.
- 54bc8b4: `OwShiftWorldY`, the window move with a tilemap redraw, the camera clamp 0xD0, the pit rule, and digging
  table rows 1-25.
- 8e5dfb5: deep respawn moves the window to the surface (deferred one frame); `SMW_OW_RISE` debug climb.
- 7936aee: spread players settle in one move.

The band is rows 9-17 rather than "4 from the edge", because of the camera clamps. Autotile now reads the world
above and below the window, which fixed 68 phantom edits.

## Review (Claude, 2026-12-21)
**Accept. Installed for the owner (7936aee).**
- **Agent's checks:**
  - A dig from world row 121 to bedrock at 508: 57 re-bases, 0 mismatches, every world check gave 0 differing tiles.
  - The climb back to y0 0 (debug rise): 0 mismatches.
  - Save underground and reload keeps the world position.
  - Online 8/9 and an online dig of 170 rows: 0 divergences.
- **My check:** I viewed the frames at 3,000 (stone shaft, ice, ore) and 9,000 (bedrock bars). The installed app's
  walk gave 0 mismatches.
- **Follow-ups:**
  - In co-op, players more than about 17 rows apart hold the window, and the lower one can't dig further. This needs
    a vertical rescue or bubble.
  - Not checked: Yoshi and carried sprites across a vertical re-base, layer 3, and the Android/Windows builds.
