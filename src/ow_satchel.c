#include "ow_satchel.h"
#include "ow_clock.h"
#include "ow_items.h"
#include <string.h>

static void Remove(OwSatchels *s, int i) {
  --s->used;
  memmove(s->bag + i, s->bag + i + 1, (s->used - i) * sizeof(OwSatchel));
  s->bag[s->used] = (OwSatchel){0};
}

void OwExpire(OwSatchels *s, uint32_t now, int days) {
  for (int i = s->used - 1; i >= 0; i--)
    if (now - s->bag[i].born >= (uint32_t)kOwDayFrames * (s->bag[i].death ? days : 1))
      Remove(s, i);
}

// Has its owner a bag newer than this one? The newest of each player is never given up.
static bool Older(const OwSatchels *s, int i) {
  for (int j = i + 1; j < s->used; j++)
    if (s->bag[j].owner == s->bag[i].owner) return true;
  return false;
}

static OwSatchel *NewBag(OwSatchels *s, int player, int x, int y, uint32_t now, bool death) {
  if (s->used == kSatchelMax) {
    int gone = -1;
    for (int i = 0; i < s->used && gone < 0; i++)  // The oldest thrown one.
      if (!s->bag[i].death && Older(s, i)) gone = i;
    for (int i = 0; i < s->used && gone < 0; i++)
      if (Older(s, i)) gone = i;
    Remove(s, gone < 0 ? 0 : gone);
  }
  OwSatchel *b = &s->bag[s->used++];
  *b = (OwSatchel){.x = x, .y = y, .born = now, .owner = player, .death = death};
  return b;
}

int OwDrop(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now, bool stack) {
  int slot = OwHandSlot(v), n = v->count[slot];
  uint8_t item = v->item[slot];
  if (!n || !OwInvTakeSelected(v)) return 0;
  OwSatchel *b = NewBag(s, player, x, y, now, false);
  b->item[0] = item;
  b->count[0] = stack ? n : 1;
  if (stack) v->item[slot] = v->count[slot] = 0;
  v->hand = 0;
  return b->count[0];
}

uint32_t OwDeathLoss(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now, uint32_t coins) {
  v->hand = 0;
  if (s->difficulty == kDeathEasy)
    return coins / 10;
  bool hard = s->difficulty == kDeathHard;
  uint8_t *worn[] = {&v->equip, &v->helm, &v->vest, &v->acc[0], &v->acc[1]};
  OwSatchel *b = NULL;
  for (int i = 0; i < (hard ? kSatchelSlots : kSatchelSlotsOld); i++) {
    uint8_t one = 1;
    uint8_t *id = i < kOwSlots ? &v->item[i] : i == kOwSlots ? &v->hitem : worn[i - kSatchelSlotsOld];
    uint8_t *n = i < kOwSlots ? &v->count[i] : i == kOwSlots ? &v->hcount : &one;
    if (!*id || !*n || OwItem(*id)->kind == kKindKey) continue;
    if (!b) b = NewBag(s, player, x, y, now, true);
    b->item[i] = *id, b->count[i] = *n;
    *id = *n = 0;
  }
  return coins / (hard ? 2 : 4);
}

int OwCollect(OwSatchels *s, OwInv *v, int player, int x, int y, uint32_t now) {
  int taken = 0;
  for (int i = 0; i < s->used; ) {
    OwSatchel *b = &s->bag[i];
    // One row lower counts too: on Yoshi a player sits higher.
    // Let the owner step away after dropping or respawning on the bag.
    if (b->x != x || (b->y != y && b->y != y + 1) || (player == b->owner && now - b->born < 45)) {
      i++;
      continue;
    }
    bool left = false;
    for (int j = 0; j < kSatchelSlots; j++) {
      while (b->count[j] && OwInvAdd(v, b->item[j]))
        b->count[j]--, taken++;
      if (b->count[j]) left = true;
      else b->item[j] = 0;
    }
    if (left) i++;
    else Remove(s, i);
  }
  return taken;
}
