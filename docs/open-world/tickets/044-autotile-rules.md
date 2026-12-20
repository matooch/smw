# 044 — Autotile rules (pure)

Phase: 3b · Depends on: — · Branch: ow/044-autotile-rules · Status: todo

## Goal
A pure function picks how a ground tile looks from its neighbours: grass top and edges where it is exposed, plain
fill where it is surrounded, like SMW's own ground. The game mapping comes later (045/046).

## Context
- Pure module and test pattern: `src/ow_inv.c` and `tests/ow_inv_test.c`.
- SMW draws ground with separate pieces: a top edge (grass), left and right sides, outer corners (top-left,
  top-right), inner corners (where a wall meets a floor), and the filled middle. Bottom edges usually stay plain fill.

## Files
- create: `src/ow_autotile.c`, `src/ow_autotile.h`, `tests/ow_autotile_test.c`
- do not touch: everything else

## Spec
```c
// Neighbour bits: which of the 8 neighbours are "same kind" (solid ground that joins up).
enum { kNbN = 1, kNbNE = 2, kNbE = 4, kNbSE = 8, kNbS = 16, kNbSW = 32, kNbW = 64, kNbNW = 128 };
typedef enum OwPiece { kPieceFill, kPieceTop, kPieceTopLeft, kPieceTopRight, kPieceLeft, kPieceRight,
  kPieceInnerTopLeft, kPieceInnerTopRight, kPieceBottom, kPieceBottomLeft, kPieceBottomRight, kPieceSingle,
  kPieceCount } OwPiece;
OwPiece OwAutotile(uint8_t neighbours);
```
- **Rules, in order.**
  1. Nothing above (no N): top. If W is also missing it is top-left, if E is missing top-right, and if both are
     missing single.
  2. N present but W missing: left. E missing: right.
  3. N, W and E all present: inner top-left if NW is missing, inner top-right if NE is missing.
  4. Otherwise: bottom pieces where S is missing (bottom, bottom-left, bottom-right).
  5. Otherwise: fill.
- Document each piece in the header with a 3x3 ASCII sketch.

## Acceptance
- [ ] No warnings, and `make test` passes. The test covers all 256 neighbour masks: every one gives a valid piece. It
      also checks hand-picked cases for each piece, and that the result never depends on bits the rule does not
      read.

## Out of scope
Map16 numbers (045), game hookup (046).

## Review (Claude, 2026-12-20)
Qwen (2c3c915, e832f90). Verdict: **accept.** `OwAutotile` follows the ticket's rule order exactly, and the tests cover all 256 masks, hand-picked cases per piece, and that unread bits don't change the result.
- Nit: several 3×3 sketches in `ow_autotile.h` draw the centre row mirrored or with the centre missing. The code and the rule list are correct; fix the sketches whenever the header is next touched (not done now: 046 is running on this branch).
