#ifndef OW_DECOR_H
#define OW_DECOR_H

// Set-dressing pass (ticket 056; BIOMES.md "Set-dressing pass"). A pure pass
// that places decorations by anchor and rule after the material pass: it
// reads the biome map (OwBiomeAt) and, for anchors that need neighbouring
// terrain, the neighbouring chunk's *materials* from OwGenChunk -- never
// another chunk's decorations. Deterministic and integer-only (WORKFLOW
// rule 7): every decision is a pure function of (seed, coordinates) or of
// the chunk's own materials plus neighbour materials.
//
// Anchors and rules (ticket 056 spec):
//   Ground top: air above a flat top tile (left and right tops on the same
//     row, plateau >= 4 wide) -- bushes and plants, spacing 6-20 columns,
//     never adjacent; pipes 2 wide, 2-6 tall, at most 1 per 2 screens.
//   Float: a block 4 above flat ground (3-5 allowed), 2 free rows above;
//     single, or a row of 4-6 on flat runs of at least 8; at most 1 per
//     16-48 columns.
//   Coin line: 2, 3 or 5 coins at 3-4 above flat ground, or an arc over a
//     gap of at least 3.
//   Span: trunks in forest (spacing 5-12), columns in ghost cellars
//     (8-16), stalks in grottos; a whole free column from floor to ceiling.
//   Ceiling: a hanging pipe in caves, at most 1 per 16-32 columns.
//   Fill: lava or water fills every connected air tile below the pocket's
//     fill row, never a lone column.
//   Path rule: no decoration blocks a 1-tile-high path.
//
// Output encoding: out[row][col] is kDecorNone (0) or kDecorX (the anchor
// tile of a decoration) or kDecorX | kDecorBody (a non-anchor tile of a body
// kind: a pipe body, a span column's tiles, a hanging pipe's body). The body
// flag is bit 7 (128), so body values never collide with the kind values
// (which are 0..12). OwDecorKind() strips the flag.
#include <stdint.h>

#include "ow_gen2.h"  // kOwChunk.

// Decoration kinds (ticket 056 enum, exact names).
typedef enum OwDecor {
	kDecorNone,
	kDecorBush,
	kDecorPlant,
	kDecorPipe,
	kDecorQBlock,
	kDecorTurnBlock,
	kDecorCoin,
	kDecorTrunk,
	kDecorColumn,
	kDecorStalk,
	kDecorHangPipe,
	kDecorLava,
	kDecorWater,
} OwDecor;

// The body flag: set on a non-anchor tile of a body kind (pipe body, span
// column tile, hanging pipe body). Bit 7 keeps it clear of the kind values.
enum { kDecorBody = 128 };

// The decoration kind of an out value (kDecorPipe | kDecorBody -> kDecorPipe).
OwDecor OwDecorKind(int out);

// The set-dressing pass (ticket 056). Reads the biome with OwBiomeAt. It
// must not depend on neighbouring chunks' decorations: anchor tests that
// need neighbours read the material from OwGenChunk of the neighbour (pure).
// out[row][col] receives the OwDecor encoding (kDecorNone, kDecorX or
// kDecorX | kDecorBody).
void OwDecorate(uint64_t seed, int cx, int cy, const uint8_t mat[kOwChunk][kOwChunk],
	uint8_t out[kOwChunk][kOwChunk]);

#endif  // OW_DECOR_H