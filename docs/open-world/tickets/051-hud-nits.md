# 051 — HUD nits from review

Phase: 3 · Depends on: 042 · Branch: ow/051-hud-nits · Status: todo

## Goal
Fix two small drawing issues found in review.

## Files
- **edit:** `src/ow_hud.c`; `tools/ow_preview.c` only if 048 is merged
- **do not touch:** everything else

## Spec
1. **Crafting page title** (ticket 039): the CRAFTING title is drawn over the top edge of the panel. Move it inside
   the panel or above it, with 2 px clear of the border.
2. **Selector outline** (ticket 042): it is 1 px wide and hard to see on grass. Draw it 2 px wide, with a 1 px dark
   outer edge (0xff000000 at 50% is fine as solid dark gray) so it reads on any tile.

## Acceptance
- [ ] No warnings, and `make test` passes.
- [ ] Frame dumps:
  - `SMW_OW_GIVE=1 SMW_OW_SCRIPT=12` at frame 400 (crafting page): the title is clear of the border.
  - `SMW_OW_SCRIPT=11` at frame 104 (mining): the gold outline is clearly visible under Mario.
- [ ] CRLF kept.

## Review (Claude, 2026-12-20)
Qwen (8837b8c). Verdict: **accept.**
- The selector is now 2 px with a dark edge and clearly visible on grass (frame viewed).
- The CRAFTING title sits above the panel with clearance.
- Nit: the title is white on the light sky, so contrast is low. A dark backing strip would fix it.
