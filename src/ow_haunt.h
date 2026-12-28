#ifndef OW_HAUNT_H
#define OW_HAUNT_H
#include <stdbool.h>
#include <stdint.h>

// Homes that stand empty, and the ghosts that move into some of them (ticket 088c). They are part of OwTowns, so that they go
// everywhere it goes. Pure, unit-tested in tests/ow_haunt_test.c; src/ow_haunt_game.c has the ghosts and the look.
//
// A village home is empty from the day in its record (OwFolk.died): it only gets a record here once it is haunted. Nothing in
// the world says since when a house in a town is empty, so each of those has one.
enum { kHauntMax = 96, kHauntNights = 3, kHauntChance = 15, kHauntTownHome = 255 };
enum { kHauntFree, kHauntEmpty, kHauntSafe, kHauntHaunted, kHauntCleared };  // Cleared: until the next morning.

// No padding: snapshots and hashes take the bytes.
typedef struct {
  int32_t left;      // Of the village or the town.
  int32_t x, y;      // The bed's cell.
  uint32_t since;    // The day it was first empty at night. Cleared: the clock when it was.
  uint32_t night;    // Day + 1 of the night in which ghosts were beaten: they are back the next.
  int8_t west, east, up, down;  // The room, from the bed. The walls are around it.
  uint8_t home;      // In the village, or kHauntTownHome.
  uint8_t state, ghosts;
  uint8_t beaten;    // A bit each, that night.
  uint8_t helpers;   // Global players who were there then.
  uint8_t pad[3];
} OwHaunt;
typedef struct { OwHaunt rec[kHauntMax]; uint32_t day; } OwHaunts;  // day: of the last morning worked out.

const OwHaunt *OwHauntHome(const OwHaunts *all, int32_t left, int home);  // A village home's record, or NULL: people can move in.
const OwHaunt *OwHauntAt(const OwHaunts *all, int x, int y, int rim);  // The haunted room with this cell in it, or in the rim around it; or NULL.
unsigned OwHauntedHomes(const OwHaunts *all, int32_t left);  // Bit per home of a village.
void OwHauntDrop(OwHaunts *all, int32_t left);  // The town is no more.
// A ghost went down in the given day's night. True when it was the last one.
bool OwHauntBeat(OwHaunt *h, int ghost, unsigned helpers, uint32_t clock);
static inline unsigned OwHauntBeaten(const OwHaunt *h, uint32_t day) { return h->night == day + 1 ? h->beaten : 0; }
#endif
