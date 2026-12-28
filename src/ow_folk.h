#ifndef OW_FOLK_H
#define OW_FOLK_H

// Villagers as people (ticket 160): who they are, how they feel about each player, their wounds, alarms and deaths.
// Pure: no game headers, unit-tested in tests/ow_folk_test.c. src/ow_folk_game.c feeds it enemies, blades and players.
//
// Who someone is comes from the seed. A record is made only for someone who was met, scared, hurt or killed, and belongs
// to the house, so whoever moves in after a death keeps the count of those who went before.
#include "ow_players.h"
#include <stdbool.h>
#include <stdint.h>
#include "ow_clock.h"

// Opposites are neighbours: t ^ 1 undoes t, for the first four pairs.
enum { kTraitBrave, kTraitTimid, kTraitCheerful, kTraitGruff, kTraitGreedy, kTraitGenerous, kTraitLazy, kTraitHardWorking,
       kTraitCurious, kTraitNightOwl, kTraits, kTraitPaired = 8 };
enum { kLevelStranger, kLevelAcquaintance, kLevelFriend, kLevelClose, kLevelBest, kLevels };

typedef struct OwPersona {
  uint8_t trait[2];
  uint8_t likes, dislikes;  // Item ids.
  uint8_t skill;            // 1-5: damage and health.
  uint8_t fights;           // Brave, or the village's guard. The rest run.
  int8_t place;             // Favorite spot, pixels from the middle of their house.
} OwPersona;

// gen: how many who lived in this house have died or moved away.
OwPersona OwPersonaOf(uint64_t seed, int32_t left, int home, int count, int gen);
bool OwHasTrait(const OwPersona *p, int trait);
static inline int OwFolkMaxHp(const OwPersona *p) { return 8 + 2 * p->skill; }
static inline int OwFolkDamage(const OwPersona *p) { return 1 + p->skill / 4; }

enum { kFolkMax = 256, kStandingMax = 32, kFolkMourning = 5, kFolkSafe = 40, kFolkSwing = 16, kFolkStrike = 8, kFolkReach = 20 };
enum { kFolkCalm, kFolkFlee, kFolkFight, kFolkDodge, kFolkReturn };
enum { kFoeNone, kFoeEnemy, kFoePlayer, kFoeBell, kFoeFollow, kFoeCover, kFoeShelter };  // Bell: a raid is on, whether or not anyone is near.
enum { kEmoteNone, kEmoteFear, kEmoteAnger, kEmoteHeart, kEmoteSad };
enum { kDidTalk = 1, kDidGift = 2, kDidTrade = 4, kDidSave = 8 };  // Once a day each.

// No padding: snapshots and hashes take the bytes.
typedef struct OwFolk {
  int32_t left;
  uint32_t died;                // Clock + 1 of the death in an empty house; 0: someone lives here.
  uint32_t hurt;                // Clock of the last wound.
  uint32_t day;                 // Day + 1 for the daily flags.
  uint16_t gen;
  uint8_t home, used;
  uint8_t points[kOwPlayers], did[kOwPlayers];    // Per global player. did: daily flags below bit 4, last key heard above.
  uint8_t wound;                // HP missing when last hurt. It heals with the clock, so it needs no steps far away.
  uint8_t grudge;               // Bit per player who killed their friend: never a friend again.
  // The moment, stepped once a frame by the first zone that has the village. Not saved.
  uint8_t mode, facing_left, swing, cool, emote, emote_left;
  int16_t x, goal;              // Pixels from the village's left. goal, near, foe: the nearest threat seen since the last step.
  uint16_t near, heat;          // heat: frames the alarm lasts without seeing a threat.
  uint32_t stepped;
  uint8_t foe, moved;
  uint8_t away, pad;            // away: how many of gen moved to a town instead of dying. Saved, up to 15.
  uint8_t tier[kOwPlayers];              // Per global player: how far their trust goes, 0-4 (ticket 231). Saved.
} OwFolk;

typedef struct OwStanding {     // How a village sees each player.
  int32_t left;
  uint32_t warned[kOwPlayers];           // Clock + 1 of the first blow; forgotten after a day.
  uint32_t since[kOwPlayers];            // Clock + 1 of the last time they turned on the player or made peace.
  uint8_t debt[kOwPlayers];              // Purses the fine costs; nonzero: hostile.
} OwStanding;

typedef struct OwFolks {
  OwFolk rec[kFolkMax];
  OwStanding village[kStandingMax];
  uint32_t villages;            // Entries in use.
  uint8_t spare, pad[3];        // Host setting: players can't hurt villagers.
} OwFolks;

OwFolk *OwFolkFind(const OwFolks *f, int32_t left, int home);
// Makes the record if needed. A full table forgets the villager players mean least to, but never a death or a grudge;
// NULL when nothing can go. Someone without a record can't be hurt, so every death has one.
OwFolk *OwFolkGet(OwFolks *f, int32_t left, int home);
void OwFolkSettle(OwFolk *a, uint32_t clock);  // A new villager moves in once the house has stood empty long enough.
int OwFolkHp(const OwFolk *a, const OwPersona *p, uint32_t clock);  // a may be NULL.
int OwFolkFriend(uint64_t seed, int32_t left, int home, int count);  // The home of their best friend in the village, or -1.

int OwLevelOf(int points);
int OwLevelDiscount(int level);  // Percent off what they sell.
int OwFolkPoints(const OwFolks *f, int32_t left, int home, int player);
void OwFolkWarm(OwFolk *a, int player, int points);  // Negative cools.
// Whoever likes one of these players most (a mask), if they are friends at least; NULL otherwise. level: how good.
const OwFolk *OwFolkBest(const OwFolks *f, unsigned players, int *level);
bool OwFolkFirst(OwFolk *a, int player, uint8_t did, uint32_t clock);  // True once a day.

// One frame. plan_x, inside: where their day has them. min, max: how far they can go, in pixels.
void OwFolkMove(OwFolk *a, const OwPersona *p, int plan_x, bool inside, int door, int min, int max, uint32_t clock);
void OwFolkThankDefender(OwFolk *a, int player);
// Level of the closest present friend, or stranger if none. Retreat until healed.
bool OwFolkJoins(const OwPersona *p, int level, int hp, bool fleeing);
void OwFolkEmote(OwFolk *a, int emote);
void OwFolkAlarm(OwFolk *a, int foe, int goal, int near);
enum { kWoundNone, kWoundHurt, kWoundDied };
int OwFolkWound(OwFolk *a, const OwPersona *p, int damage, uint32_t clock);

const OwStanding *OwStandingFind(const OwFolks *f, int32_t left);
bool OwHostile(const OwFolks *f, int player, int32_t left);
bool OwWarned(const OwFolks *f, int player, int32_t left, uint32_t clock);
uint32_t OwFine(const OwFolks *f, int player, int32_t left, int keys);
// A player hurt or killed someone. witnesses: bit per home that saw it. True when this is what turns the village.
bool OwBlame(OwFolks *f, uint64_t seed, int32_t left, int home, int count, unsigned witnesses, int player, bool died, uint32_t clock);
void OwMakePeace(OwFolks *f, int player, int32_t left, uint32_t clock);

#endif
