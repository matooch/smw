#ifndef OW_QUEST_H
#define OW_QUEST_H

// What a villager asks before they trust a player (tickets 230-235). Pure: unit-tested in tests/ow_quest_test.c.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { kQuestDefeat, kQuestBring, kQuestHouse, kQuestKeys };

typedef struct OwQuest { uint8_t kind, what, n; } OwQuest;  // what: the enemy's sprite id or the item. n: how many.

// What this villager (role: kNpcTrader..kNpcInnkeeper) asks for to reach tier 1-4.
OwQuest OwQuestFor(uint64_t seed, uint32_t who, int role, int tier);
bool OwQuestCounts(OwQuest q, int sprite);  // A defeated enemy of this kind counts.
int OwQuestText(OwQuest q, char *out, size_t size);  // "DEFEAT 10 GOOMBAS", at most 24 letters.
int OwQuestShort(OwQuest q, int have, char *out, size_t size);  // "GOOMBAS 4/10"

#endif
