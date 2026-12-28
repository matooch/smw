// Open-world autotile rules (ticket 044). Pure; see ow_autotile.h.
#include "ow_autotile.h"

OwPiece OwAutotile(uint8_t n) {
  const uint8_t N = n & kNbN, E = n & kNbE, S = n & kNbS, W = n & kNbW;
  if (!N)  // 1. Nothing above: top edge, or an outer corner, or a lone tile.
    return !W && !E ? kPieceSingle : !W ? kPieceTopLeft : !E ? kPieceTopRight : kPieceTop;
  if (!W)  // 2. N present, W missing: left side.
    return kPieceLeft;
  if (!E)  // 2. N present, E missing: right side.
    return kPieceRight;
  // 3. N, W and E all present: inner corner where a wall meets a floor.
  if (!(n & kNbNW))
    return kPieceInnerTopLeft;
  if (!(n & kNbNE))
    return kPieceInnerTopRight;
  // 4. Otherwise: bottom edge where S is missing.
  if (!S)
    return !(n & kNbSW) ? kPieceBottomLeft : !(n & kNbSE) ? kPieceBottomRight : kPieceBottom;
  // 5. Otherwise: filled middle.
  return kPieceFill;
}