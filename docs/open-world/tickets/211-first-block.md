# 211 — You hit the block you can touch, not the one behind it

Phase: fixes · Depends on: 192 · Agent: Qwen · Branch: ow/211-first-block · Status: queued 2026-12-24

**Owner:** "A brick that is behind another should not be diggable, even if I can reach it. If I am aiming at a brick in front of me, and my reach is past
that, I should only hit the one I can touch."

## Files
- edit: src/ow_aim.c, src/ow_aim.h, src/ow_edit.c, tests/ow_aim_test.c, src/coop.c (only the protocol number)
- do not touch anything else. All of these have LF line endings.

## Facts
- `OwPlayerTarget(p, &tx, &ty)` in src/ow_edit.c gives the tile the player acts on. With the mouse (kOwAimPointer) it returns false when
  `OwAimVisible` finds a block in the way. With a controller (kOwAimStepped) it returns the selector's tile, up to 2 away, with no check: that is the fault.
- `AimBlocks(tx, ty)` in the same file says whether a tile blocks. `OwAimAnchor` gives the player's own tile.
- The selector drawing in src/ow_hud.c calls `OwPlayerTarget`, so it follows by itself.

## Steps
1. In src/ow_aim.c add a pure function: `void OwAimFirst(int cx, int cy, int *tx, int *ty, bool (*blocks)(int tx, int ty));` It walks from the
   anchor tile (cx, cy) towards (*tx, *ty), which is at most 2 columns and 2 rows away, and moves (*tx, *ty) to the first blocking tile on the
   way, or leaves it. The anchor tile and the tile above it (the player's body) never block. For a straight line it checks the tile between. For a
   diagonal, a way counts as open if one of the two side tiles of each diagonal step is open; if both are blocked, the target is the one in
   the direction the offset is larger, and on a tie the horizontal one.
2. In `OwPlayerTarget`, after `OwAimStepped`, call it with `AimBlocks`.
3. With the mouse: when the pointer is on a block that is in reach but hidden behind others, act on the first block on the straight line from the
   player's middle (x + 8, y + 24) to the pointer's tile, instead of nothing. Out of reach stays nothing. Put the walk into src/ow_aim.c too and
   share the code with `OwAimVisible` where it is simple.
4. Placing (`OwPlaceTarget`) with a pointer on a block still places against its near side.
5. Raise the co-op protocol number by one.

## Accept
- [ ] `make -j8` without warnings, `make test` passes, with new tests: two blocks in a row, a gap then a block, up, down, all four diagonals with none, one
      and both side tiles blocked, and a target that is air behind a wall.
- [ ] A headless run with SMW_OW_PADPLAY (see /Users/bigman/Github/smw-night/tools/debug-switches.md) and SMW_OW_LOG=1 with the selector 2 ahead at a wall two
      blocks thick: the first "ow mine break" is the near block, the second the far one. Paste both lines.
- [ ] A run with SMW_OW_SELFCHECK=1 with 0 mismatches.
