#ifndef OW_RAID_H
#define OW_RAID_H
#include "ow_clock.h"
#include "ow_village.h"

enum { kRaidDusk = kOwDayFrames * 60 / 100, kRaidSites = 8 };
// Up to eight villages per night. Retain each night's results through the
// following day. At dawn the survivor mask freezes (zero means victory).
typedef struct {
  int32_t left;
  uint32_t night;
  uint16_t survivors;  // One-based night. Bit zero is the captain.
  uint8_t keys, horns;  // Dusk tier and calls already made, even after unloading.
  // Transient, shared between zones. Door damage is lost on reload.
  uint32_t stepped;
  uint16_t siege[5];  // One per town actor.
  uint16_t pad;
} OwRaid;

typedef struct {
  OwRaid sites[kRaidSites];
  uint32_t forced;
} OwRaids;

typedef struct {
  int32_t x, y;
  uint8_t member, sprite, tile, ticks;
  uint8_t state, timer, facing_left, banner;
} OwRaider;

enum { kRaidWalk, kRaidWarning, kRaidCharge, kRaidOpening };
uint8_t OwRaidSprite(int keys, int member, uint32_t roll);
int OwRaidReward(int keys, int residents);
int OwRaidCount(int base, unsigned players);
int OwRaidCaptainHp(int keys);
bool OwRaidChuck(int k);

bool OwRaidDue(uint64_t seed, int32_t left, uint32_t day);
bool OwRaidTarget(const OwVillage *v, int x, int y, uint8_t current, uint8_t generated);
OwRaid *OwRaidFreeSlot(OwRaids *raids, uint32_t night);
OwRaid *OwRaidFind(OwRaids *raids, int32_t left, uint32_t night);
bool OwRaidClosed(OwRaids *raids, int32_t left, uint32_t clock);
void OwRaidStep(void);
void OwDoorStep(void);  // Enemies at shut doors; after everything that steers them.
#endif
