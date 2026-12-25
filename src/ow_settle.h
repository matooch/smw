#ifndef OW_SETTLE_H
#define OW_SETTLE_H
#include <stdbool.h>
#include <stdint.h>

// Tickets 236, 237: the first village fills up as the players do things for it. Pure.
typedef struct {
  uint32_t day;           // Of the last arrival.
  uint8_t here;           // Bit per home whose first villager has come.
  uint8_t news;           // Home + 1 of who came last, for a banner.
  uint8_t trader, smith;  // Home + 1 where they live when a player has their own house; 0 = their own.
  int32_t left;           // Ticket 237: the village this is about, the first one.
} OwSettle;

typedef struct {
  int quests;                // Done, by anybody.
  bool station, key, died;   // A bench or furnace near; a key won; a villager died the day before.
} OwSettleWhy;

int OwSettleStart(int count);  // Mask of the homes lived in from the first day.
// Once each morning. claimed: mask of the homes that are a player's. True: somebody came.
bool OwSettleMorning(OwSettle *s, int count, unsigned claimed, OwSettleWhy why, uint32_t day);
int OwSettleRole(const OwSettle *s, int home);  // Who lives (or would live) in that home.
// Other villages: the mask of the homes lived in, by the columns from the first spawn.
int OwSettleDistant(uint64_t seed, int32_t left, int count, int distance);
#endif
