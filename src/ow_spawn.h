#ifndef OW_SPAWN_H
#define OW_SPAWN_H

// Open-world enemy spawn rules and HP table (ticket 040). Pure: no game headers, unit-tested in
// tests/ow_spawn_test.c. Every result is a pure function of (seed, frame, x, y, biome,
// alive, night): integer math only, no stream state, no clock or libc random (WORKFLOW rule 7).

#include <stdint.h>
#include <stdbool.h>

#include "ow_biome.h"

// Shells can change sprite id and regain HP without starting a new life.
static inline void OwRewardStep(uint16_t *paid, int slot, int status) {
  if (status <= 1) *paid &= ~(1u << slot);  // Vacant or initializing.
}

static inline bool OwClaimReward(uint16_t *paid, int slot) {
  uint16_t bit = 1u << slot;
  if (*paid & bit) return false;
  *paid |= bit;
  return true;
}

// Use world biome ids, plus the two plains variants.
enum { kOwBiomeDesert = kBiomeIdCount, kOwBiomeSnow, kOwBiomeCount };
static inline bool OwUndergroundTable(int id) {
  return id >= kBiomeIdUpperCaverns && id < kBiomeIdCount;
}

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
  kOwSprCharginChuck = 0x91, kOwSprRex = 0xAB, kOwSprSpikeTop = 0x2E, kOwSprSwooper = 0xBE,
  kOwSprLakitu = 0x1E, kOwSprBigBoo = 0x28, kOwSprWiggler = 0x86,
};

// The four native histories hold 64 interleaved X,Y samples each. Reserve
// the bank even during initialization, before the first sprite tick.
static inline unsigned OwWigglerBanks(const uint8_t *status, const uint8_t *id) {
  unsigned banks = 0;
  for (int k = 0; k < 12; k++)
    if (status[k] && id[k] == kOwSprWiggler)
      banks |= 1u << (k & 3);
  return banks;
}

static inline void OwShiftWigglerY(uint8_t *table, unsigned banks, int px) {
  for (int b = 0; b < 4; b++)
    if (banks & (1u << b))
      for (int i = 1; i < 128; i += 2)
        table[b * 128 + i] += px;
}

static inline bool OwGhost(uint8_t id) {
  return id == 0x37 || id == 0x38 || id == 0xae || id == kOwSprBigBoo;
}

typedef struct OwEnemyDef {
  uint8_t sprite, hp, damage, coins, item, quantity, odds;  // Drop chance 1 in odds.
} OwEnemyDef;
typedef struct OwSpawnEntry { uint8_t sprite, weight; } OwSpawnEntry;

const OwSpawnEntry *OwEnemyTable(int biome, int *count);
const OwEnemyDef *OwEnemyBySprite(uint8_t sprite);
int OwContactDamage(uint8_t sprite);
// One spawn decision per call. Returns a sprite id or 0. Deterministic in all inputs.
//   frame: simulation frame; x, y: candidate world tile; alive: enemies alive now; night: 0/1
// No spawn when alive >= cap (4 by day, 6 at night, 6 underground); otherwise a spawn chance of
// about 1 in 120 per call by day, 1 in 60 at night or underground, then a weighted pick from the
// table, all from OwHash3(seed ^ frame-mix, x, y).
uint8_t OwSpawnPick(uint64_t seed, uint32_t frame, int x, int y, int biome, int alive, bool night);

#endif
