#ifndef OW_SCENE_H
#define OW_SCENE_H

// Things to climb on the surface (ticket 164): stacked hills, giant mushrooms and flowers, trees, block rows and coin
// lines. Columns are split into cells of kOwSceneW; each cell holds one group, wholly inside it, built from (seed, cell)
// alone, so a chunk paints the same tiles whichever chunk is generated first.
//
// The ground never moves: everything stands on OwSurface2, so an existing world keeps its edits on the ground.
// Hill tops, crowns and caps are solid from above only and the rest is walked past; block rows leave 3 free rows.
#include <stdbool.h>
#include "ow_gen2.h"

enum { kOwSceneW = 40, kOwSceneRise = 4 };  // Rise: the most rows from one place to stand to the next.

// The look and shape family of a surface column.
typedef enum OwStyle {
	kStyleMeadow, kStyleDesert, kStyleSnow, kStyleForest, kStyleSky, kStyleNight, kStyleKingdom, kStyleCount
} OwStyle;
OwStyle OwStyleOf(uint64_t seed, int x);

// Paints the groups that reach chunk (cx, cy) over the air of `out`.
void OwScenePaint(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);

// Ticket 192: the lone trees between the groups came later. A cell near one, for worlds from before: its columns, crown
// and ground. False when (x, y) is not within 3 cells of one.
typedef struct OwGrove { int l, r, top, ground; } OwGrove;
bool OwGroveNear(uint64_t seed, int x, int y, OwGrove *out);

#endif
