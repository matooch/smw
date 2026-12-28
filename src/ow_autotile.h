#ifndef OW_AUTOTILE_H
#define OW_AUTOTILE_H

// Open-world autotile rules (ticket 044). Pure: no game headers, unit-tested in tests/ow_autotile_test.c.
// A ground tile picks its look from its 8 neighbours: the bits say which neighbours are "same kind"
// (solid ground that joins up). SMW draws ground with separate pieces; the game mapping to Map16
// numbers comes later (tickets 045/046).
//
// Each piece is sketched below as a 3x3 grid: the centre is the tile itself, `#` is a neighbour of the
// same kind (ground that joins up), `.` is not. The sketch shows one canonical neighbourhood; the rule
// may ignore some of the other cells (see OwAutotile).
#include <stdint.h>

// Neighbour bits: which of the 8 neighbours are "same kind".
enum { kNbN = 1, kNbNE = 2, kNbE = 4, kNbSE = 8, kNbS = 16, kNbSW = 32, kNbW = 64, kNbNW = 128 };

typedef enum OwPiece {
  kPieceFill,           // Filled middle, nothing exposed.
                        // ###
                        // ###
                        // ###
  kPieceTop,            // Top edge, exposed above.
                        // ...
                        // ###
                        // ###
  kPieceTopLeft,        // Outer top-left corner: N and W missing.
                        // ...
                        // #..
                        // ###
  kPieceTopRight,       // Outer top-right corner: N and E missing.
                        // ...
                        // ..#
                        // ###
  kPieceLeft,           // Left side: N present, W missing.
                        // ###
                        // #..
                        // ###
  kPieceRight,          // Right side: N present, E missing.
                        // ###
                        // ..#
                        // ###
  kPieceInnerTopLeft,   // Inner corner, wall meets floor on the left: NW missing.
                        // .##
                        // ###
                        // ###
  kPieceInnerTopRight,  // Inner corner, wall meets floor on the right: NE missing.
                        // ##.
                        // ###
                        // ###
  kPieceBottom,         // Bottom edge: S missing, SW and SE present.
                        // ###
                        // ###
                        // ...
  kPieceBottomLeft,     // Bottom-left corner: S and SW missing.
                        // ###
                        // ###
                        // #..
  kPieceBottomRight,    // Bottom-right corner: S and SE missing.
                        // ###
                        // ###
                        // ..#
  kPieceSingle,         // Isolated tile: N, W and E all missing (S may or may not be).
                        // ...
                        // ...
                        // ...
  kPieceCount
} OwPiece;

// The piece a ground tile takes from its neighbour bits, by these rules in order:
// 1. no N: top; W missing too: top-left; E missing too: top-right; both missing: single.
// 2. N present, W missing: left; E missing: right.
// 3. N, W and E all present: NW missing: inner top-left; NE missing: inner top-right.
// 4. Otherwise: S missing: SW missing: bottom-left; SE missing: bottom-right; else bottom.
// 5. Otherwise: fill.
// The result never depends on bits the rule does not read.
OwPiece OwAutotile(uint8_t neighbours);

#endif