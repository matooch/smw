// Open-world inventory (ticket 015). Pure; see ow_inv.h.
#include "ow_inv.h"

bool OwInvAdd(OwInv *v, uint8_t item) {
  for (int i = 0; i < kOwSlots; i++)
    if (v->item[i] == item && v->count[i] < kOwMaxStack) {
      v->count[i]++;
      return true;
    }
  for (int i = 0; i < kOwSlots; i++)
    if (!v->item[i]) {
      v->item[i] = item;
      v->count[i] = 1;
      return true;
    }
  return false;
}

uint8_t OwInvSelectedItem(const OwInv *v) { return v->item[v->selected]; }

bool OwInvTakeSelected(OwInv *v) {
  int s = v->selected;
  if (!v->item[s])
    return false;
  if (--v->count[s] == 0)
    v->item[s] = 0;
  return true;
}

void OwInvInput(OwInv *v, uint8_t lr) {
  uint8_t down = lr & ~v->prev, up = v->prev & ~lr;
  for (int b = 0; b < 2; b++)  // Ages count frames since the press; a held button keeps aging.
    v->age[b] = (down >> b & 1) ? 0 : v->age[b] < 255 ? v->age[b] + 1 : 255;
  // A new press joins a button that is held and went down at most kOwChordFrames ago (or went down this frame).
  if (down && !v->chorded && lr == (kOwBtnL | kOwBtnR) && v->age[0] <= kOwChordFrames && v->age[1] <= kOwChordFrames) {
    v->chorded = 1;
    v->open ^= 1;
  }
  if (!v->chorded)  // A release after a chord moves nothing; the gesture ends when both are up.
    for (int b = 0; b < 2; b++)
      if (up >> b & 1)
        v->selected = (v->selected + (b ? 1 : kOwHotbar - 1)) % kOwHotbar;
  if (!lr)
    v->chorded = 0;
  v->prev = lr;
}
