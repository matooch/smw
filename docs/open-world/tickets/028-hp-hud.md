# 028 — Hearts above the hotbar

Phase: 3 · Depends on: 025 · Branch: ow/028-hp-hud · Status: todo

## Goal
Each local player's HP shows as 10 small hearts just above their hotbar (2 HP per heart: full, half, empty).

## Context
- The hotbar is drawn by the port in `src/ow_hud.c` (`OwHudDraw`), with small `Fill`/`Text` helpers on a canvas. Read
  how one bar per local player is placed (2P draws two bars side by side) and put the hearts above each bar, inside
  the bar's width.
- HP is `g_ow.hp[p].hp`, max `kOwMaxHp` (`src/ow_hp.h`, ticket 025).
- Frame dump: `SMW_SHOT=FRAME:PATH[:quit]` writes a BMP (`src/frame_dump.c`, ticket 013); `sips -s format png` converts it.
- Draw hearts as original pixel art from `Fill` calls (e.g. a 7x6 heart from a few rectangles), red full, dark empty,
  half = left half red. No ROM graphics.

## Files
- edit: `src/ow_hud.c` only
- do not touch: everything else

## Acceptance
- [ ] No warnings, `make test` passes.
- [ ] `SMW_SHOT=300:/private/tmp/ow028a.bmp:quit ./smw --open-world 1234` → 10 full hearts above the hotbar.
- [ ] With 026 merged: `SMW_OW_HURT_EVERY=100 SMW_SHOT=700:/private/tmp/ow028b.bmp:quit ./smw --open-world 1234` → fewer
      hearts (say which count you expected and what the log printed).
- [ ] Convert both to PNG next to the BMPs; list their paths in the report.

## Out of scope
Armor display, numbers, animations.

## Review (Claude, 2026-12-19)
Qwen (0d1b350). Verdict: **accept.** PNGs viewed: 10 hearts above the hotbar, partly empty after hits, original art from Fill calls.
