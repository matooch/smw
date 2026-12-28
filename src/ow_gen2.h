#ifndef OW_GEN2_H
#define OW_GEN2_H

// Open-world chunk generator v2 (ticket 034, unbounded width in 054, biome
// map from ow_biome.h in 055). Pure function of (seed, x, y): every tile
// depends only on those three values, so chunks join seamlessly and
// generation is deterministic on every platform. Integers only (WORKFLOW
// rule 7). Not connected to the game yet (the game still uses the old
// 2048-wide ow_gen.c world). See ow_gen2.c for the layers.
//
// The world is unbounded across (ticket 054): chunk cx is an int32 in
// [kOwGen2MinCx, kOwGen2MaxCx] (= tile x in [-1,000,000, 999,999]); depth
// stays kOwWorld2H rows. No side walls; the bedrock floor remains.
#include <stdint.h>

// OwWorldChunk also runs on the terrain worker. Its memoized generator
// inputs and scratch data belong to the calling thread.
#if defined(_MSC_VER)
#define OW_THREAD_LOCAL __declspec(thread)
#elif defined(__GNUC__)
#define OW_THREAD_LOCAL __thread
#else
#define OW_THREAD_LOCAL _Thread_local
#endif

#include "ow_biome.h"  // OwSurfaceBiome, OwSurfaceBlend (ticket 055).

enum {
	kOwChunk = 32,
	kOwWorld2H = 512,
	kOwGen2MinCx = -31250,  // Leftmost chunk column (tile x = -1,000,000).
	kOwGen2MaxCx = 31249    // Rightmost chunk column (tile x = 1,000,031).
};

typedef enum OwMat {
	kMatAir, kMatGrass, kMatDirt, kMatStone, kMatSand, kMatGravel, kMatClay, kMatMud, kMatSnow,
	kMatIce, kMatCopper, kMatIron, kMatSilver, kMatGold, kMatGem, kMatBedrock,
	kMatCoal = 19,  // 16-18 are inventory power-ups.
	// Generated structures, outside the natural material range.
	kMatCastleStone = 21,  // Structure only, no inventory item.
	kMatWood = 23, kMatBench = 24, kMatFurnace, kMatBrick, kMatGlass,
	kMatNova = 31, kMatCount,
	kMatPlank = 52, kMatRoof, kMatBackWall, kMatDoor, kMatBed, kMatChest, kMatVillageBench,
	kMatStalk, kMatCap, kMatCoinBlock, kMatUsedBlock,
	// Ticket 144, numbered far from the item ids: tiles that are never items.
	kMatWater = 240, kMatLava,  // Generated in closed basins; they never flow.
	kMatLedge,                  // Solid from above only: a walkway, mushroom cap or root, by biome. Mines as wood.
	kMatStoneBrick = 99, kMatFence, kMatLamp, kMatSign, kMatRope, kMatAnvil, kMatPot, kMatCharmTable, kMatBanner,
	kMatTrough = 108, kMatNest,
	kMatDoorShut = 149,  // Ticket 192: a kMatDoor that is closed, and solid. Only ever an edit; mined it is a door again.
	kMatTuft = 160, kMatPlant, kMatBush,
	// Ticket 164: surface scenery. Tops are solid from above only. A hill's number is how far back it stands.
	kMatHillTop, kMatHillTop1, kMatHillTop2, kMatHill, kMatHill1, kMatHill2,
	kMatLeafTop, kMatLeaf,
	kMatPipe, kMatCoin,
	kMatSpikes,  // Ticket 239: walked into, and it hurts. Mines as stone.
	kMatEnd
} OwMat;

static inline int OwLiquid(int id) {
	return id == kMatWater || id == kMatLava;
}

static inline int OwHillTop(int id) {
	return id >= kMatHillTop && id <= kMatHillTop2;
}

static inline int OwHillBody(int id) {
	return id >= kMatHill && id <= kMatHill2;
}

// Solid from above only.
static inline int OwOneWay(int id) {
	return id == kMatLedge || id == kMatCap || id == kMatLeafTop || OwHillTop(id);
}

static inline int OwDoor(int id) {
	return id == kMatDoor || id == kMatDoorShut;
}

// The item whose hardness and drop a tile has.
static inline int OwMineAs(int id) {
	return id == kMatVillageBench ? kMatBench : id == kMatLedge ? kMatStalk : OwHillTop(id) ? kMatDirt : id == kMatLeafTop || id == kMatLeaf ? kMatWood :
	       id == kMatPipe || id == kMatSpikes ? kMatStone : id == kMatDoorShut ? kMatDoor : id;
}

static inline int OwFoliage(int id) {
	return id >= kMatTuft && id <= kMatBush;
}

static inline int OwCraftedBlock(int id) {
	return id == kMatDoorShut || (id >= kMatBench && id <= kMatGlass) || (id >= kMatPlank && id <= kMatChest) ||
	       (id >= kMatStoneBrick && id <= kMatBanner) || id == kMatTrough || id == kMatNest;
}

static inline int OwNaturalMaterial(int id) {
	return (unsigned)id <= kMatBedrock || id == kMatCoal || id == kMatNova || id == kMatWood;
}

// Surface family of column x (ticket 055 biome map; the old OwBiome band
// enum of 034 is gone -- desert and snow are now material variants picked
// per region by the generator).
typedef enum OwGenVariant { kVariantPlain, kVariantDesert, kVariantSnow } OwGenVariant;
OwGenVariant OwColumnVariant(uint64_t seed, int x);
OwSurfaceFamily OwSurfaceBiomeOf(uint64_t seed, int x);
int     OwSurface2(uint64_t seed, int x);  // Surface row (0 = top of world).
int     OwCavern(uint64_t seed, int x, int y);  // Large cavern noise only, excluding narrow tunnels.
int     OwCaveCoinBlock(uint64_t seed, int x, int y);
int     OwShaftNear(uint64_t seed, int x, int d);  // A shaft mouth within d columns of x.
int     OwBackRock(uint64_t seed, int x, int y);  // The plain rock of a cell, carved or not; no ores.
void    OwGenChunk(uint64_t seed, int cx, int cy, uint8_t out[kOwChunk][kOwChunk]);  // out[row][col], material ids.

#endif
