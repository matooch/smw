# 042 — Selector: show which tile Y breaks and X places

Phase: 5 · Depends on: 041 · Branch: ow/042-selector · Status: todo

## Goal
Each local player sees an outline on the tile their next action hits: the block Y would break, or the air tile
where X would place. It helps a lot with a controller.

## Context
- The aim tile is `OwAimTarget` (`src/ow_aim.c`), called in `OwPlayerEdit` with the player loaded. The HUD is drawn
  by the port in `src/ow_hud.c` after the frame, on the screen pixels, per local player (`CoopLocalPlayer()`).
- **Tile to screen.** The tile is a window column/row (level table). On screen, x = tile * 16 minus the layer 1
  X scroll, and y = tile * 16 minus the layer 1 Y scroll. Find the right RAM variables: grep for
  `mirror_current_layer1_xpos` / `ypos` in `src/variables.h`, and check how the frame's camera is set in co-op. Use
  the values the frame was drawn with.
- **Drawing reads only.** The selector must not change any simulation state. Recomputing the aim in the drawing code
  from the player's saved context (`SmwPlayerCtxByte(p, …)`, like `OwInvUiDraw` reads the position) is fine, because
  `OwAimTarget` is pure.

## Files
- edit: `src/ow_hud.c`, `src/ow_hud.h`, and the caller that draws the HUD (only to pass what is needed)
- do not touch: simulation files

## Spec
- **Which tile.** If the aim tile is solid and breakable, outline it white; while mining (037 state), the outline is
  yellow. If it is air and X could place there (041 rules: a solid neighbour, and the selected item is a block),
  outline it light blue. Otherwise draw nothing.
- **Look.** A 1 px outline 16 x 16, scaled like the rest of the HUD. It is hidden while the inventory screen is open.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] Frame dumps (`SMW_SHOT`) show the outline on the block in front of Mario, and on an air tile next to a block
      with dirt selected (`SMW_OW_GIVE=1`). Give the PNG paths, and say how you checked that the outline sits exactly
      on the tile.
- [ ] `SMW_OW_SELFCHECK=1` prints only "ok" lines (the selector must not change the hash).

## Out of scope
Mouse aiming (later; it needs the aim to travel in the online input stream).

## Review (Claude, 2026-12-20)
Qwen (69894ba, 8e3238c), on the retry after the first try timed out. Verdict: **accept with fix.** The colours follow the rules: white for breakable, gold while mining, light blue only where X can place. It is drawn per local player and skipped while the screen is open or the player is dying.
- I merged ow/041 into it (477be47).
- **Fix (21f93f6):** x added `window_x0` to a window-relative tile, so after a re-base the outline was drawn off screen. Checked at x0=512: it now draws under Mario.
- The frame at x0=0 shows the gold outline exactly on the mined grass tile.
- Nit: a 1 px outline is hard to see; ticket 051 makes it 2 px.
