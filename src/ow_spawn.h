#ifndef OW_SPAWN_H
#define OW_SPAWN_H

// Open-world enemy spawn rules and HP table (ticket 040). Pure: no game headers, unit-tested in
// tests/ow_spawn_test.c. Every result is a pure function of (seed, frame, x, y, biome, underground,
// alive, night): integer math only, no stream state, no clock or libc random (WORKFLOW rule 7).

#include <stdint.h>
#include <stdbool.h>

// kOwBiomeCount counts surface tables. The cave result selects underground=true.
enum { kOwBiomePlains = 0, kOwBiomeForest, kOwBiomeDesert, kOwBiomeSnow, kOwBiomeCount, kOwBiomeCave = kOwBiomeCount };

// World coordinates, independent of the current terrain window and edits.
int OwSpawnBiome(uint64_t seed, int x, int y);

// Euclidean tile radius, inclusive. The reader also sees pending edits.
enum { kOwSafeRadius = 8 };
static inline bool OwSpawnNearTorch(int x, int y, bool (*torch)(int, int)) {
  for (int dy = -kOwSafeRadius; dy <= kOwSafeRadius; dy++)
    for (int dx = -kOwSafeRadius; dx <= kOwSafeRadius; dx++)
      if (dx * dx + dy * dy <= kOwSafeRadius * kOwSafeRadius && torch(x + dx, y + dy))
        return true;
  return false;
}

// One off-camera column. Protected cells cannot support or contain a spawn.
enum { kSpawnBlocked, kSpawnFree, kSpawnSolid };
int OwCaveSpawnRow(const uint8_t *column, int height, int playerRow, bool ceiling);

// SMW sprite ids of the open-world enemies. Verified against this port's Spr<hex id>_<Name>
// naming and the slot tables (kSprStatus08SpriteNormalPtrs in smw_01.c, HandleExtraSprites in
// smw_03.c): note Swooper is 0xBE (Spr0BE_Swooper); 0x2B is Sumo Lightning (Spr02B_SumoLightning).
enum {
  kOwSprKoopaGreen = 0x04, kOwSprKoopaRed = 0x05, kOwSprBobOmb = 0x0D, kOwSprGoomba = 0x0F,
  kOwSprBuzzyBeetle = 0x11, kOwSprSpiny = 0x13, kOwSprDryBones = 0x30, kOwSprMontyMole = 0x4D,
  kOwSprParaGoomba = 0x10, kOwSprCheepCheep = 0x15, kOwSprSumoBro = 0x9A,
  kOwSprCharginChuck = 0x91, kOwSprRex = 0xAB, kOwSprSwooper = 0xBE,
};

typedef struct OwEnemyDef { uint8_t sprite, hp, damage, weight; } OwEnemyDef;  // weight: relative spawn chance

// The table for `biome`, or the cave table when `underground` (then `biome` is ignored). NULL and
// *count = 0 for a biome outside 0..kOwBiomeCount-1.
const OwEnemyDef *OwEnemyTable(int biome, bool underground, int *count);
// The definition of an SMW sprite id, NULL if it is not an open-world enemy. A sprite in several
// tables returns the first entry found, checking surface tables before the cave.
const OwEnemyDef *OwEnemyBySprite(uint8_t sprite);
int OwContactDamage(uint8_t sprite);
// One spawn decision per call. Returns a sprite id or 0. Deterministic in all inputs.
//   frame: simulation frame; x, y: candidate world tile; alive: enemies alive now; night: 0/1
// No spawn when alive >= cap (4 by day, 6 at night, 6 underground); otherwise a spawn chance of
// about 1 in 120 per call by day, 1 in 60 at night or underground, then a weighted pick from the
// table, all from OwHash3(seed ^ frame-mix, x, y).
uint8_t OwSpawnPick(uint64_t seed, uint32_t frame, int x, int y, int biome, bool underground, int alive, bool night);

#endif