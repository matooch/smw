# 009 — Place a block with X

Phase: 1 · Depends on: 008 · Branch: ow/009-place · Status: todo

## Goal
X aimed at an air tile places one block type (dirt) there, unless a player's body overlaps that tile.

## Context
- Same aim and call site as 008: `OwPlayerEdit` decides dig vs place by whether the target is solid (QUESTIONS G1a).
- Player hitbox: SMW player is 16 wide, 16 (small) or 32 (big) tall from `player_ypos`; check every active player,
  not only the one placing.
- `g_ow.selected[p]` holds the block (always dirt in Phase 1); L/R cycling is a later ticket.

## Files
- edit: `src/ow_edit.c` only

## Acceptance
- [ ] `make -j8` builds with no warnings (`-Werror` is on).
- [ ] `make test` passes.
- [ ] Build a 5-block staircase and climb it.
- [ ] Placing into your own body or the other player's body does nothing.
- [ ] Holding X does not alternate dig/place on the same tile within one press (a press acts once; hold repeats
  only the same action as the first).
- [ ] Determinism: the WORKFLOW §6 two-instance run (3,600 frames) shows no "Game state diverged".

## Out of scope
Inventory counts, other block types.
