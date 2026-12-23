#ifndef OW_WELL_H
#define OW_WELL_H

#include <stdint.h>
#include <stdbool.h>
#include "ow_boss.h"
#include "ow_raid.h"

// Only awakened wilderness wells need storage. Wind unlocks village wells by seed.
enum { kWellMax = 128, kWellNone = INT32_MIN };
// Travel pipes are built by players: 2 x 2 cells of kMatPipe. x is the left column, y the row of the rim.
enum { kPipeMax = 64 };
typedef struct { int32_t x, y; } OwPipe;
typedef struct {
  int32_t x[kWellMax];
  uint32_t count;
  OwPipe pipe[kPipeMax];  // In the order they were built.
  uint32_t pipes;
} OwWells;

typedef struct {
  int32_t origin, cursor, target;
  int32_t origin_y, target_y;  // Pipes only: a well's follows from its column.
  uint8_t open, pending, pipe, reserved;
} OwWellMenu;

int OwWellInRegion(uint64_t seed, int region);
void OwWellForget(void);
int OwVillageWell(uint64_t seed, int x);
struct OwWorldEdits;
bool OwWellUnbuilt(const struct OwWorldEdits *edits, int x, int floor);
bool OwWellBlocked(const OwBoss *bosses, const OwRaids *raids, uint32_t clock);
bool OwWellAwake(const OwWells *w, int x);
bool OwWellWake(OwWells *w, int x);
int OwPipeAt(const OwWells *w, int x, int y);  // The travel pipe that has this cell, or -1.
bool OwPipeAdd(OwWells *w, int x, int y);
void OwPipeDrop(OwWells *w, int i);

#endif
