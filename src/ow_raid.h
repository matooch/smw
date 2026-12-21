#ifndef OW_RAID_H
#define OW_RAID_H
#include "ow_clock.h"
#include "ow_village.h"

enum { kRaidDusk = kOwDayFrames * 60 / 100, kRaidSites = 4 };
// At most one site per player. Retain each night's results through the
// following day. At dawn the survivor mask freezes (zero means victory).
typedef struct {
  int32_t left;
  uint32_t night, survivors;  // One-based night. Bit zero is the captain.
} OwRaid;

typedef struct {
  OwRaid sites[kRaidSites];
  uint32_t forced;
} OwRaids;

typedef struct {
  int32_t x, y;
  uint8_t member, sprite, tile, ticks;
} OwRaider;

bool OwRaidDue(uint64_t seed, int32_t left, uint32_t day);
bool OwRaidTarget(const OwVillage *v, int x, int y, uint8_t current, uint8_t generated);
OwRaid *OwRaidFind(OwRaids *raids, int32_t left, uint32_t night);
bool OwRaidClosed(OwRaids *raids, int32_t left, uint32_t clock);
void OwRaidStep(void);
#endif
