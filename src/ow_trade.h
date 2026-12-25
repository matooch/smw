#ifndef OW_TRADE_H
#define OW_TRADE_H
#include "ow_dialogue.h"
#include "ow_inv.h"

typedef struct OwMarket {
  OwDialogue *state;
  uint32_t day;
  int32_t left;
  uint8_t player, keys;  // key mask
  uint8_t trust;         // Ticket 234: the villager's, 1-4. 0: no trust is asked for, as in older worlds.
} OwMarket;

int OwPurseLeft(OwMarket market, uint32_t npc);
enum { kOwStockMax = 6 };
typedef struct {
  uint8_t stock[kOwStockMax], slots[kOwSlots];
  int buys, sells;
} OwOffers;

enum { kOwUpgradeBars = 3, kOwIronBar = 33 };
typedef struct {
  uint8_t slot, result, bar, price;
} OwUpgrade;

int OwUpgrades(const OwInv *v, OwUpgrade list[kOwSlots]);
const char *OwUpgradeRefusal(const OwInv *v, uint32_t coins, OwUpgrade u, int trust);
int OwTrustDiscount(int trust, int off);  // off plus what trust takes off, at most 25 together.
int OwPrice(uint8_t item, bool sell, int off);  // off: percent off what they sell (OwLevelDiscount).
OwOffers OwTradeOffers(uint64_t seed, uint32_t npc, const OwInv *v, uint8_t keys, int trust);
void OwTradeInput(OwTalk *talk, uint64_t seed, OwInv *v, uint32_t *coins, int dx, int dy, bool confirm, int off, OwMarket market);
#endif
