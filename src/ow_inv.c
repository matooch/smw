// Open-world inventory (ticket 015). Pure; see ow_inv.h.
#include "ow_inv.h"

uint8_t OwItemPowerUp(uint8_t item) {
  return item == kOwItemMushroom ? 1 : item == kOwItemCape ? 2 : item == kOwItemFlower ? 3 : 0;
}

bool OwItemIsBlock(uint8_t item) { return item >= 1 && item < kOwTileCount; }

bool OwInvAdd(OwInv *v, uint8_t item) {
  if (!OwItemPowerUp(item))  // Power-up items never stack (ticket 029): each takes its own slot.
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

void OwInvCursor(OwInv *v, int dx, int dy) {
  v->cursor = ((v->cursor / 8 + dy + 4) % 4) * 8 + (v->cursor % 8 + dx + 8) % 8;
}

void OwInvPick(OwInv *v) {
  int s = v->cursor;
  // Same item: top the stack up - except power-up items, which never stack (ticket 029).
  if (v->hcount && v->item[s] == v->hitem && !OwItemPowerUp(v->hitem)) {
    int n = kOwMaxStack - v->count[s] < v->hcount ? kOwMaxStack - v->count[s] : v->hcount;
    v->count[s] += n;
    v->hcount -= n;
    if (!v->hcount)
      v->hitem = 0;
    return;
  }
  uint8_t item = v->item[s], count = v->count[s];  // Otherwise swap (empty on either side is fine).
  v->item[s] = v->hitem, v->count[s] = v->hcount;
  v->hitem = item, v->hcount = count;
}

void OwInvReturnHeld(OwInv *v) {
  while (v->hcount && OwInvAdd(v, v->hitem))
    v->hcount--;
  v->hitem = v->hcount = 0;
}
