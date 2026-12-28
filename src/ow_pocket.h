#ifndef OW_POCKET_H
#define OW_POCKET_H

// The shapes of the underground biomes (ticket 144): what a tile inside a pocket or the lava layer is. Pure and
// integer-only, like the rest of the generator; every tile is a function of (seed, x, y) alone, so chunks join.
#include "ow_gen2.h"

enum { kOwPocketRim = -1 };  // Not this biome's choice: the ordinary caves run through here.

// `b` and `depth` as OwDeepBiomeAt gave them for (x, y). Returns kOwPocketRim, kMatAir, a passable or liquid tile, or
// OwPocketBody(b) for rock.
int OwPocketTile(uint64_t seed, int x, int y, OwBiomeId b, int depth);
static inline OwMat OwPocketBody(OwBiomeId b) { return b == kBiomeIdRootHollow ? kMatDirt : kMatStone; }

#endif
