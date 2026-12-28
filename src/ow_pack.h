#ifndef OW_PACK_H
#define OW_PACK_H

#include "ow_craft.h"

// The source stays occupied until commit. This intent follows the player in
// OwActs (rollback only), never the on-disk inventory.
typedef struct OwPack {
  uint8_t source, item, count, amount, splitting;
  uint8_t recipe[kStationCount];  // Last inspected row per station, plus one.
} OwPack;

// OwPad.slot distinguishes a pointer action from keyboard and pad commands.
// The cell is a slot/recipe plus one or a button from the reserved range.
enum { kPackRelease = 4, kPackClick, kPackRight };
enum {
  kPackInteract = 180, kPackStackSimilar, kPackMove = 190, kPackSplit, kPackQuick, kPackLess, kPackMore,
  kPackOne, kPackHalf, kPackPrev, kPackNext, kPackClose, kPackCancel, kPackUp, kPackDown, kPackTab = 250,
  kPackRows = 6
};

void OwPackHold(OwInv *v, const OwPack *p);
void OwPackCancel(OwPack *p);
void OwPackPick(OwInv *v, OwPack *p);
void OwPackSplit(OwInv *v, OwPack *p, int command);
void OwPackQuick(OwInv *v, OwPack *p);
int OwPackItem(const OwInv *v, int cell);
int OwPackList(const OwInv *v, uint8_t *list, int *row);
bool OwPackSelectRecipe(OwInv *v, int recipe);
void OwPackStation(OwInv *v, OwPack *p, int station);

#endif
