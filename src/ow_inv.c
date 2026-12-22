// Open-world inventory (ticket 015). Pure; see ow_inv.h.
#include "ow_inv.h"
#include "ow_craft.h"  // Ticket 039: the recipe table for the crafting page.
#include "ow_items.h"

uint8_t OwItemPowerUp(uint8_t item) { return OwItem(item)->power_up; }

// True for placeable block items: a block kind with a game tile (ticket 036: blocks
// without one can be held and crafted but placing them does nothing).
bool OwItemIsBlock(uint8_t item) {
  const OwItemDef *d = OwItem(item);
  return d->kind == kKindBlock && d->map16 != 0;
}

bool OwInvAdd(OwInv *v, uint8_t item) {
  if (OwItem(item)->kind == kKindKey) return false;  // Story slots only.
  uint8_t max = OwItem(item)->max_stack;  // Ticket 036: the table's stack size; max 1 (power-ups, picks) never merges.
  for (int i = 0; i < kOwSlots; i++)
    if (v->item[i] == item && v->count[i] < max) {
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
  if (!v->item[s] || OwItem(v->item[s])->kind == kKindKey)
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
      if (up >> b & 1) {
        if (v->open)
          OwInvPageFlip(v);  // Ticket 039: while the screen is open a lone L / R release flips the page.
        else
          v->selected = (v->selected + (b ? 1 : kOwHotbar - 1)) % kOwHotbar;
      }
  if (!lr)
    v->chorded = 0;
  v->prev = lr;
}

void OwInvCursor(OwInv *v, int dx, int dy) {
  if (v->cursor == 32) {  // The equip cell (ticket 030): left/right do nothing; down wraps to row 0, up to row 3.
    if (dx)
      return;
    v->cursor = dy > 0 ? 0 : dy < 0 ? 24 : 32;
    return;
  }
  if (dy > 0 && v->cursor / 8 == 3) {  // Down from the last row goes to the equip cell.
    v->cursor = 32;
    return;
  }
  v->cursor = ((v->cursor / 8 + dy + 4) % 4) * 8 + (v->cursor % 8 + dx + 8) % 8;
}

void OwInvPick(OwInv *v) {
  if (v->cursor == 32) {  // The equip cell (ticket 030): only power-up items go in or out.
    if (!v->hcount) {
      if (v->equip)  // Nothing held: unequip into the hand.
        v->hitem = v->equip, v->hcount = 1, v->equip = 0;
    } else if (OwItemPowerUp(v->hitem)) {
      if (!v->equip) {  // Equip it; the rest (none: power-ups do not stack) stays held.
        v->equip = v->hitem;
        if (--v->hcount == 0)
          v->hitem = 0;
      } else if (v->hcount == 1) {  // Swap the held power-up with the equipped one.
        uint8_t e = v->equip;
        v->equip = v->hitem, v->hitem = e;
      }
    }
    return;
  }
  int s = v->cursor;
  if (OwItem(v->item[s])->kind == kKindKey || OwItem(v->hitem)->kind == kKindKey) return;
  // Same item: top the stack up to its max_stack - except items that never stack (max 1, ticket 029/036).
  uint8_t max = OwItem(v->hitem)->max_stack;
  if (v->hcount && v->item[s] == v->hitem && max > 1) {
    int n = max - v->count[s] < v->hcount ? max - v->count[s] : v->hcount;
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

void OwInvPageFlip(OwInv *v) {
  if (v->hcount)
    OwInvReturnHeld(v);  // Ticket 039: a held stack goes back before the page changes.
  v->page ^= 1;
}

int OwListMove(int cursor, int dy, int count) {
  if (!count) return 0;
  if (cursor >= count) cursor = count - 1;
  return (cursor + dy + count) % count;
}

void OwInvRecipeMove(OwInv *v, int dy) {
  if (dy)
    v->rcursor = OwListMove(v->rcursor, dy, kOwRecipeCount);  // Wraps both ways.
}

void OwInvCraftPick(OwInv *v) {
  // shortcut: every station counts as available (0xff); station proximity comes with station blocks.
  if (v->rcursor < (uint8_t)kOwRecipeCount)
    OwCraft(v, &kOwRecipes[v->rcursor], 0xff);
}
