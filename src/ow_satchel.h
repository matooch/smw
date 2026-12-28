#ifndef OW_SATCHEL_H
#define OW_SATCHEL_H
#include "ow_inv.h"

enum { kSatchelMax = 32, kSatchelSlots = kOwSlots + 6, kSatchelSlotsOld = kOwSlots + 1, kDropHold = 30 };
enum { kDeathNormal, kDeathEasy, kDeathHard };

// World tiles, oldest first. Past the pack: the stack on the cursor, then what was worn (ticket 220: equip, helm, vest, 2 acc).
typedef struct OwSatchel {
  int32_t x;
  uint32_t born;
  int16_t y;
  uint8_t owner, death;
  uint8_t item[kSatchelSlots], count[kSatchelSlots];
} OwSatchel;

typedef struct OwSatchels {
  OwSatchel bag[kSatchelMax];
  uint8_t used, difficulty, pad[2];
} OwSatchels;

// A bag from a death lies `days` days, one thrown by hand a day.
void OwExpire(OwSatchels *s, uint32_t now, int days);
int OwCollect(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now);
int OwDrop(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now, bool stack);
uint32_t OwDeathLoss(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now, uint32_t coins);
#endif
