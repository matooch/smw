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

## Review (Claude, 2026-12-19)
Implemented by a Sonnet subagent on `ow/009-place` (1148cfe), branched from `ow/008-dig`.
Verdict: **accept, pending the owner's play checks.**
- `OwSetTile` writes 0x100 by running GenerateTile kind 2, then patching the table and the queued stripe's 4 Map16 words.
- Dig or place is latched on the first frame of a press and kept in `g_ow.edit_mode[4]`, which is snapshotted and hashed.
- The body-overlap check covers all simultaneous players. It is pure and unit-tested.
- Trace results:
  - A 5-step staircase was built and climbed.
  - Placing into your own body or player 2's body is blocked.
  - Holding X never alternates between dig and place.
  - VRAM updates.
  - The self-check with 30 edits passed 7 windows.
- `make -j8` gives no warnings and `make test` is ok ×4.
- Follow-ups for the owner to decide:
  - The full 16-px body box blocks placing in front unless Mario is flush with the tile.
  - Dead or bubbled players still block placement.
- Seen in passing: host and joiner both started with `--open-world 1234` ran 4,200 frames with no divergence, but no
  edits went through the netplay input path. Ticket 010 covers this.

## Owner check (2026-12-19)

Passed on ow/010-online-seed, seed 1234: terrain shows with no enemies, X digs, X places, placed blocks can be climbed. Placing/collecting UX still to be designed.
