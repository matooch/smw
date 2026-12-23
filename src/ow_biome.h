#ifndef OW_BIOME_H
#define OW_BIOME_H

// Pure biome map (ticket 055, BIOMES.md "Biome map"). Surface families come
// as regions of 300-900 columns along X with blended edges; underground
// biomes are chosen by depth band, and the cavern bands can hold pocket
// biomes seeded in Worley cells. Every function is a pure function of
// (seed, coordinates): deterministic on every platform, unbounded in x, and
// integer-only (WORKFLOW rule 7). No game state, no stream order.
#include <stdint.h>

// Surface families (ticket 055: desert and snow stay material variants of
// plains and are not surface families).
typedef enum OwSurfaceFamily {
	kSurfacePlains,
	kSurfaceForest,
	kSurfaceSky,
	kSurfaceNight,
	kSurfaceKingdom,
	kSurfaceFamilyCount
} OwSurfaceFamily;

// Biome ids returned by OwBiomeAt: the five surface families, the three
// depth-layer biomes, then the pocket biomes.
typedef enum OwBiomeId {
	kBiomeIdPlains = 0,
	kBiomeIdForest,
	kBiomeIdSky,
	kBiomeIdNight,
	kBiomeIdKingdom,
	kBiomeIdUpperCaverns,
	kBiomeIdDeepCaverns,
	kBiomeIdLavaLayer,
	// Pocket biomes (cavern layers only).
	kBiomeIdFloodedMaze,
	kBiomeIdLavaCave,
	kBiomeIdGhostCellar,
	kBiomeIdCastleRuins,
	kBiomeIdMushroomGrotto,
	kBiomeIdRootHollow,
	kBiomeIdCount
} OwBiomeId;

// Depth bands of OwBiomeAt, returned by OwLayerAt.
typedef enum OwBiomeLayer {
	kOwLayerSurface,     // Surface band: from the surface tile down to 30 rows below.
	kOwLayerUpperCaverns,
	kOwLayerDeepCaverns,
	kOwLayerLava,        // The last 60 rows above the floor (kOwWorld2H - 4).
	kOwLayerAboveSurface // Any tile above the surface column.
} OwBiomeLayer;

// The surface family of column x: regions of 300-900 columns along x.
// Deterministic, unbounded in x, seamless across x = 0.
OwSurfaceFamily OwSurfaceBiome(uint64_t seed, int x);
int OwRegionStart(uint64_t seed, int region);
int OwSurfaceRegion(uint64_t seed, int x);  // The region's index along x: one family per region.

enum { kOwHousePitch = 13 };
static inline int OwVillageWidth(int n) { return kOwHousePitch * n + 2; }

// House count (0 outside), and first column of the flat site.
int OwVillageSite(uint64_t seed, int x, int *leftOut);

// Blend of column x toward its neighbouring region: *other receives the
// family of the region x leans toward, and the return value is the 0..256
// weight toward *other. Outside a transition the weight is 0 and *other is
// the column's own family. Inside one (16-32 columns wide, the window
// [B - L, B) just left of the boundary) the weight is monotonic from 0 at
// the left edge to 256 at the last window column, so a generator can lerp
// surface height and materials across it without a step at the boundary.
int OwSurfaceBlend(uint64_t seed, int x, int *other);

// Depth band of row y under column x. `surfaceRow` is the surface row of
// column x (OwSurface2). Rows above the surface are kOwLayerAboveSurface.
OwBiomeLayer OwLayerAt(int x, int y, int surfaceRow);

// The biome at tile (x, y). `surfaceRow` is the surface row of column x.
// Inside a pocket cell of the cavern layers it returns that pocket biome;
// otherwise it returns the layer biome (the surface family in the surface
// band). Pure: no pocket depends on another.
OwBiomeId OwBiomeAt(uint64_t seed, int x, int y, int surfaceRow);

// The shaped underground biome at (x, y) (ticket 144): a pocket, whose ragged rounded outline lies inside its cell and
// always covers the cell's middle 60 x 30, or the lava layer below its ragged top. kBiomeIdCount in ordinary rock.
// *depth is how many tiles in from the outline (x, y) is (1 = the outermost), set unless kBiomeIdCount.
OwBiomeId OwDeepBiomeAt(uint64_t seed, int x, int y, int *depth);
// The pocket whose rectangle (kOwBiomePocketW x kOwBiomePocketH from *x0, *y0) holds (x, y), above the lava layer: a
// stronghold's own (ticket 082) or an ordinary cell. kBiomeIdCount if there is none.
OwBiomeId OwPocketOrigin(uint64_t seed, int x, int y, int *x0, int *y0);

// Pocket cells of the cavern layers (ticket 055): Worley-style cells of
// about kOwBiomePocketW x kOwBiomePocketH tiles. `cx`/`cy` are the cell
// coordinates of (x, y) (cell origin at cx*kOwBiomePocketW,
// cy*kOwBiomePocketH; the mapping floors, so negative coordinates land in
// the right cell and there is no seam at x = 0).
enum { kOwBiomePocketW = 80, kOwBiomePocketH = 60 };
void OwPocketCell(int x, int y, int *cx, int *cy);

// The pocket biome of cell (cx, cy), or kOwBiomeIdCount when the cell is not
// a pocket: a cell becomes a pocket with probability 1/6 (from
// OwHash3(seed, cell)), and its kind is picked from the hash with depth
// weights (castle ruins and the lava cave deep only, the root hollow shallow
// only). Pure function of (seed, cx, cy).
OwBiomeId OwPocketKind(uint64_t seed, int cx, int cy);

#endif  // OW_BIOME_H
