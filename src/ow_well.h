#ifndef OW_WELL_H
#define OW_WELL_H

#include <stdint.h>
#include <stdbool.h>
#include "ow_boss.h"
#include "ow_raid.h"

// Only awakened wilderness wells need storage. Wind unlocks village wells by seed.
enum { kWellMax = 128, kWellNone = INT32_MIN };
typedef struct {
  int32_t x[kWellMax];
  uint32_t count;
} OwWells;

typedef struct {
  int32_t origin, cursor, target;
  uint8_t open, pending, reserved[2];
} OwWellMenu;

int OwWellInRegion(uint64_t seed, int region);
void OwWellForget(void);
int OwVillageWell(uint64_t seed, int x);
struct OwWorldEdits;
bool OwWellUnbuilt(const struct OwWorldEdits *edits, int x, int floor);
bool OwWellBlocked(const OwBoss *bosses, const OwRaids *raids, uint32_t clock);
bool OwWellAwake(const OwWells *w, int x);
bool OwWellWake(OwWells *w, int x);

#endif
