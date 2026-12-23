#ifndef OW_SATCHEL_H
#define OW_SATCHEL_H
#include "ow_inv.h"

enum { kSatchelMax = 32, kSatchelSlots = kOwSlots + 1, kDropHold = 30 };
enum { kDeathNormal, kDeathEasy, kDeathHard };

// World tiles, oldest first. Extra stack for a death with a stack on the cursor.
typedef struct OwSatchel {
  int32_t x;
  uint32_t born;
  int16_t y;
  uint8_t owner, death;
  uint8_t item[kSatchelSlots], count[kSatchelSlots], pad[2];
} OwSatchel;

typedef struct OwSatchels {
  OwSatchel bag[kSatchelMax];
  uint8_t used, difficulty, pad[2];
} OwSatchels;

void OwExpire(OwSatchels *s, uint32_t now);
int OwCollect(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now);
int OwDrop(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now, bool stack);
uint32_t OwDeathLoss(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now, int keys, uint32_t coins);
#endif
