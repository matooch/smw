#ifndef OW_WORLD_H
#define OW_WORLD_H

// Open-world terrain window and tile ids (ticket 003). Phase 1 window:
// 512 columns x 27 rows = 32 screens x 16 columns, the size of a horizontal
// level's tile table (blocks_map16_table_lo at g_ram+0xC800).
// Tile ids are our own; ticket 005 maps them to Map16.
#include <stdint.h>
#include "ow_gen2.h"

enum { kOwWindowW = 512, kOwWindowH = 27, kOwWorldW = 2048 };  // World: 4 windows wide (ticket 020).

typedef enum OwTile {
	kOwAir = 0,
	kOwGrass,
	kOwDirt,
	kOwStone,
	kOwTileCount,
	kOwTorch = 20,
	kOwPlank = kMatPlank, kOwRoof, kOwBackWall, kOwDoor, kOwBed, kOwChest, kOwVillageBench, kOwStalk, kOwCap,
	kOwCoinBlock = kMatCoinBlock, kOwUsedBlock = kMatUsedBlock,
	kOwTuft = kMatTuft, kOwPlant = kMatPlant, kOwBush,
	kOwWater = kMatWater, kOwLava, kOwLedge,
	kOwCoin = kMatCoin
} OwTile;

static inline int OwPassable(int t) {
	return t == kOwAir || t == kMatWood || (t >= kMatLamp && t <= kMatRope) || t == kOwTorch || t == kMatTrough || t == kMatNest || t == kMatBanner || OwFoliage(t) || OwLiquid(t) ||
	       OwOneWay(t) || OwHillBody(t) || t == kMatLeaf || t == kMatCoin || t == kMatSpikes || (t >= kOwBackWall && t <= kOwCap);
}

// Scenery a player reaches through, digs past and builds over, like air.
static inline int OwAirLike(int t) {
	return t == kOwAir || OwLiquid(t) || OwHillBody(t) || t == kOwCoin;
}

// Ground or side walls carry a torch. A neighbouring back wall can
// anchor it in any direction. Other walk-through props never support it.
static inline int OwTorchSupported(int left, int right, int above, int below) {
	return !OwPassable(left) || !OwPassable(right) || !OwPassable(below) || OwOneWay(below) ||
	       left == kOwBackWall || right == kOwBackWall || above == kOwBackWall || below == kOwBackWall;
}

// Fills one window of tiles from a seed. Pure: same seed -> same bytes,
// on every machine (integer-only, no state outside out).
void  OwGenWindow(uint64_t seed, uint8_t out[kOwWindowH][kOwWindowW]);
// Columns x0..x0+w-1 (w <= kOwWindowW) of the kOwWorldW-wide world into out[][0..w-1]. Column x is the same in any window.
void  OwGenColumns(uint64_t seed, int x0, int w, uint8_t out[kOwWindowH][kOwWindowW]);
int   OwSurfaceRow(uint64_t seed, int x); // row of the grass tile in column x

// Ticket 102: the game's world is generator v2 (src/ow_gen2.c): 512 rows deep, material ids = tile ids (OwMat 0-15).
enum { kOwWorldRows = 512, kOwWorldCenter = 300 };
// One generated tile (a chunk cache keyed by chunk, evicted first-in first-out, sits behind it: pure, same answer
// whatever the cache holds). Rows above the world are air, below it bedrock.
unsigned OwGeneratedChunks(void);  // Synchronous misses only, for frame timing.
void OwGeneratorSetRules(int rules);  // Worker-local setup. Never touches the live chunk cache.
void OwCacheChunk(uint64_t seed, int cx, int cy, const uint8_t tiles[kOwChunk][kOwChunk]);
int OwChunkCached(uint64_t seed, int cx, int cy);
uint8_t OwGenTile(uint64_t seed, int x, int y);
// After a cut, visit only surviving natural crown tiles. Both callbacks use world coordinates.
void OwFellCrown(uint64_t seed, int x, int y, int trunk, uint8_t (*read_tile)(int, int),
                 void (*fell)(int, int, int, int), int player);

// Ticket 229: the rules a world was made with, low nibble plus bit 4 for landmarks and bit 6 for scattered chests and wild power-ups (278); bit 3 for the last four landmarks (287) (0: before there were any). New ground and growing villages only
// where the number allows; the generator gets it through the setter, as it gets the strongholds' places.
// These IDs are stored in the save and sent by the host before generation.
// Rules 0 and 1 retain the unbounded layout and the original fort placements.
enum { kOwSlopes = 1 };  // rules2
enum { kOwSmall = 2, kOwMedium = 3, kOwLarge = 4, kOwBounded = kOwSmall, kOwLastLandmarks = 8, kOwLandmarks = 16, kOwLookouts = 32, kOwTroves = 64, kOwNestAndWreck = 128, kOwRulesNow = kOwSmall | kOwLastLandmarks | kOwLandmarks | kOwLookouts | kOwTroves | kOwNestAndWreck };
static inline int OwWorldWidth(int rules) {
	rules &= 7;
	return rules == kOwLarge ? 8400 : rules == kOwMedium ? 6400 : rules >= kOwBounded ? 4200 : 0;
}
void    OwWorldSetRules(int rules);
int     OwWorldRules(void);
static inline int OwWorldLeft(void) { return kOwWorldCenter - OwWorldWidth(OwWorldRules()) / 2; }
static inline int OwWorldRight(void) { return kOwWorldCenter + OwWorldWidth(OwWorldRules()) / 2 - 1; }
static inline int OwInWorld(int x) {
	int half = OwWorldWidth(OwWorldRules()) / 2;
	return !half || (x >= kOwWorldCenter - half && x < kOwWorldCenter + half);
}
void    OwWorldForget(void);  // The strongholds have moved (OwFortSetPlaces): what was generated before is stale.
// The window at world column x0, world row y0 (table row 0): out[row][col].
void    OwGenWindowAt(uint64_t seed, int x0, int y0, uint8_t out[kOwWindowH][kOwWindowW]);
// World row of table row 0 for a start at world column col: the generated surface lands on table row 16.
int     OwStartY0(uint64_t seed, int col);

#endif
