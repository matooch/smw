#ifndef OW_TRADE_H
#define OW_TRADE_H
#include "ow_dialogue.h"
#include "ow_inv.h"

typedef struct OwMarket {
  OwDialogue *state;
  uint32_t day;
  int32_t left;
  uint8_t player, keys;  // key mask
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
const char *OwUpgradeRefusal(const OwInv *v, uint32_t coins, OwUpgrade u);
int OwPrice(uint8_t item, bool sell, int off);  // off: percent off what they sell (OwLevelDiscount).
OwOffers OwTradeOffers(uint64_t seed, uint32_t npc, const OwInv *v, uint8_t keys);
void OwTradeInput(OwTalk *talk, uint64_t seed, OwInv *v, uint32_t *coins, int dx, int dy, bool confirm, int off, OwMarket market);
#endif
