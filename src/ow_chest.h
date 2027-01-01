#ifndef OW_CHEST_H
#define OW_CHEST_H

#include "ow_players.h"
#include "ow_inv.h"
#include "ow_village.h"

// Coins are a wallet credit, never an inventory item. Empty records prevent rerolls.
enum { kChestCoins = 255, kChestCols = 8, kChestSlots = 32, kChestMax = 512 };
typedef struct {
  int32_t x, y;
  uint8_t item[kChestSlots], count[kChestSlots];
} OwChest;
typedef struct {
  uint32_t used;
  OwChest entries[kChestMax];
} OwChestTable;
typedef struct {
  uint16_t index;  // One-based, zero when closed.
  uint8_t side, row;
} OwChestMenu;
typedef struct {
  OwChestTable table;
  OwChestMenu menu[kOwPlayers];  // Global player ids, shared across zones.
} OwChests;

bool OwChestAccess(const OwClaims *claims, int player, uint64_t seed, int x, int y);
bool OwChestPlace(OwChestTable *table, int x, int y);
OwChest *OwChestOpen(OwChestTable *table, uint64_t seed, int x, int y);
OwChest *OwChestOpenFor(OwChestTable *table, uint64_t seed, int x, int y, const OwInv *inv);
void OwChestMove(OwChest *chest, OwInv *inv, uint32_t *coins, int side, int row);
// Grid index 0..7 is the chest, followed by four rows of pack slots.
void OwChestNavigate(OwChestMenu *menu, int dx, int dy);
int OwChestStackSimilar(OwChest *chest, OwInv *inv);
void OwChestMine(OwChests *state, OwInv *inv, uint32_t *coins, uint64_t seed, int x, int y);
#endif
