#ifndef OW_YOSHI_H
#define OW_YOSHI_H

// Yoshis (ticket 171a): one record each, shared by the whole world, is the only truth. Pure: no game headers, unit-tested in
// tests/ow_yoshi_test.c. src/ow_yoshi_game.c moves them and lends a rider's Yoshi to the original game's sprite.
//
// An id is never used twice and a dead Yoshi stays dead. Only the owner rides, so "ridden" needs no second player.
#include "ow_players.h"
#include <stdbool.h>
#include <stdint.h>
#include "ow_clock.h"

enum { kYoshiMax = 32, kYoshiHatchDays = 2, kYoshiMeals = 3, kYoshiHp = 12, kYoshiHealFrames = 1200, kYoshiFullDays = 3,
       kYoshiReach = 14, kYoshiRows = 6,  // A home's nests, troughs and bed, in tiles from the nest.
       kYoshiNames = 32, kYoshiColors = 4 };
enum { kYoshiNone, kYoshiEgg, kYoshiBaby, kYoshiGrown, kYoshiDead };
enum { kYoshiAtHome, kYoshiOut, kYoshiRidden };  // Out: standing where left or running home.
enum { kYoshiGreen, kYoshiRed, kYoshiBlue, kYoshiYellow };
enum { kYoshiFast, kYoshiStrong, kYoshiHungry, kYoshiTraits };
enum { kFeedNo, kFeedFull, kFeedYes, kFeedGrown };
enum { kYoshiSpottedEgg = 141, kYoshiHatchFeed = 120 };  // Item ids.

// No padding: snapshots and hashes take the bytes.
typedef struct OwYoshi {
  uint32_t id;
  uint32_t born;            // Day it hatches or hatched.
  uint32_t fed;             // Baby: day + 1 of its last meal. Grown: the first day it is hungry.
  uint32_t hurt;            // Clock of the last wound.
  int32_t home_x, home_y;   // World tile of its nest.
  int32_t x, y;             // World pixels: the middle of its feet.
  uint8_t stage, place, owner, color, trait, name, meals;
  uint8_t wound;            // HP missing when last hurt. It heals with the clock, so it needs no steps far away.
  uint16_t flee, cooldown;  // Simulation frames remaining, even outside all loaded windows.
  // The moment, stepped once a frame by the first zone that has it. Not saved.
  uint32_t stepped;
  int16_t vy;
  uint8_t facing_left, walking, emote, emote_left, safe, pad;  // safe: frames no blow counts.
} OwYoshi;

typedef struct OwYoshiNote { uint32_t clock; uint8_t code, rec; uint16_t pad; } OwYoshiNote;  // What a player is told. Not saved.

typedef struct OwYoshis {
  OwYoshi rec[kYoshiMax];
  uint32_t last_id;
  OwYoshiNote note[kOwPlayers];  // Global player numbers.
} OwYoshis;

static inline uint32_t OwYoshiDay(uint32_t clock) { return clock / kOwDayFrames; }
static inline bool OwYoshiAlive(const OwYoshi *a) { return a->stage && a->stage != kYoshiDead; }
const char *OwYoshiName(const OwYoshi *a);
const char *OwYoshiTrait(const OwYoshi *a);
OwYoshi *OwYoshiFind(OwYoshis *t, uint32_t id);
OwYoshi *OwYoshiAway(OwYoshis *t, int owner);  // The one this player has out or rides. One at a time.
OwYoshi *OwYoshiEggAt(OwYoshis *t, int x, int y);
int OwYoshiHousehold(const OwYoshis *t, int x, int y);  // The living whose nest is within reach of this one.
static inline int OwYoshiRoom(int troughs) { return 2 + 2 * (troughs > 2 ? 2 : troughs); }
// NULL when every record is a living Yoshi. A full table forgets the one that died first.
OwYoshi *OwYoshiLay(OwYoshis *t, uint64_t seed, int owner, int x, int y, uint32_t clock);
void OwYoshiHome(OwYoshi *a);
bool OwYoshiHatch(OwYoshi *a, uint32_t clock);  // True on the frame the shell breaks.
int OwYoshiFeed(OwYoshi *a, int item, uint32_t clock);  // One of kFeed*. The caller takes the item.
int OwYoshiFood(const OwYoshi *a, uint32_t clock);  // Days of food left; zero: hungry.
static inline bool OwYoshiWantsFood(const OwYoshi *a, uint32_t clock) {
  return a->stage == kYoshiBaby ? a->fed != OwYoshiDay(clock) + 1 : a->stage == kYoshiGrown && !OwYoshiFood(a, clock);
}
enum { kYoshiRunFrames = 1200, kYoshiBiteFrames = 600 };
static inline int OwYoshiMaxHp(const OwYoshi *a) { return kYoshiHp + 4 * (a->trait == kYoshiStrong); }
static inline int OwYoshiDays(const OwYoshi *a) { return kYoshiFullDays - (a->trait == kYoshiHungry); }
static inline int OwYoshiRunSpeed(int speed) { return speed + speed / 8; }
bool OwYoshiTick(OwYoshi *a);  // True on returning home.
bool OwYoshiBite(OwYoshi *a);
bool OwYoshiRename(OwYoshi *a, int player, int x, bool right);
int OwYoshiHealth(const OwYoshi *a, uint32_t clock);
bool OwYoshiWound(OwYoshi *a, int damage, uint32_t clock);  // True when it dies.
const char *OwYoshiCheck(const OwYoshis *t);  // NULL when the table makes sense.

#endif
