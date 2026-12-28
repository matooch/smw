#ifndef OW_QUEST_H
#define OW_QUEST_H

// What a villager asks before they trust a player (tickets 230-235). Pure: unit-tested in tests/ow_quest_test.c.
#include "ow_players.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "ow_folk.h"
#include "ow_inv.h"
#include "ow_story.h"

enum { kQuestDefeat, kQuestBring, kQuestHouse, kQuestKeys };

typedef struct OwQuest { uint8_t kind, what, n; } OwQuest;  // what: the enemy's sprite id or the item. n: how many.

// What this villager (role: kNpcTrader..kNpcInnkeeper) asks for to reach tier 1-4.
OwQuest OwQuestFor(uint64_t seed, uint32_t who, int role, int tier);
bool OwQuestCounts(OwQuest q, int sprite);  // A defeated enemy of this kind counts.
int OwQuestText(OwQuest q, char *out, size_t size);  // "DEFEAT 10 GOOMBAS", at most 24 letters.
int OwQuestShort(OwQuest q, int have, char *out, size_t size);  // "GOOMBAS 4/10"

// Quests that are running, up to four a player. The villager is named by village and home.
typedef struct OwQuestEntry {
  int32_t left;
  uint8_t home, tier, count;  // tier: what it leads to, 1-4. count: enemies defeated.
  uint8_t used;               // 0: free. Else the villager's role + 1, and above it the low bits of who lives there.
} OwQuestEntry;
enum { kQuestSlots = 4 };
typedef struct OwQuestLog { OwQuestEntry e[kOwPlayers][kQuestSlots]; } OwQuestLog;

static inline int OwQuestRole(const OwQuestEntry *e) { return (e->used & 7) - 1; }
OwQuest OwQuestOf(uint64_t seed, const OwQuestEntry *e);
OwQuestEntry *OwQuestFind(OwQuestLog *log, int player, int32_t left, int home);
// False when all four are in use, or one names this villager already.
bool OwQuestTake(OwQuestLog *log, int player, int32_t left, int home, int role, int tier, int gen);
void OwQuestDrop(OwQuestEntry *e);
unsigned OwQuestDefeat(OwQuestLog *log, uint64_t seed, int player, int sprite);  // Bit per entry that became complete.
void OwQuestSweep(OwQuestLog *log, const OwFolks *f);  // Drops those whose villager died or is not who they were.
// How far an entry is: enemies are counted in it, keys and houses are read from the story, things from the bag.
int OwQuestHave(OwQuest q, const OwStory *story, const OwInv *bag, const OwQuestEntry *e, int player);
// The tier that counts (f may be NULL). Rules 0 and the founder of a town: at least 1.
int OwTrust(int rules, const OwFolk *f, int player, bool founder);

#endif
