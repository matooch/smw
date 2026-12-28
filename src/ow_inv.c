// Open-world inventory (ticket 015). Pure; see ow_inv.h.
#include "ow_inv.h"
#include "ow_pack.h"
#include "ow_craft.h"  // Ticket 039: the recipe table for the crafting page.
#include "ow_items.h"

uint8_t OwItemPowerUp(uint8_t item) { return OwItem(item)->power_up; }

// True for placeable block items: a block kind with a game tile (ticket 036: blocks
// without one can be held and crafted but placing them does nothing).
bool OwItemIsBlock(uint8_t item) {
  const OwItemDef *d = OwItem(item);
  return (d->kind == kKindBlock && d->map16 != 0) || OwItemWall(item);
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

void OwInvSelect(OwInv *v, int slot) {
  if (slot < kOwHotbar) v->selected = slot;
  v->hand = slot >= kOwHotbar ? slot : 0;
}

uint8_t OwInvSelectedItem(const OwInv *v) { return v->item[OwHandSlot(v)]; }

bool OwInvTakeSelected(OwInv *v) {
  int s = OwHandSlot(v);
  if (!v->item[s] || OwItem(v->item[s])->kind == kKindKey)
    return false;
  if (--v->count[s] == 0) {
    v->item[s] = 0;
    v->hand = 0;
  }
  return true;
}

int OwArmor(const OwInv *v) {
  static const uint8_t defense[256] = {[76] = 1, 1, 2, 2, 3, [81] = 1, 2, 2, 3, 4};
  return defense[v->helm] + defense[v->vest];
}

bool OwWears(const OwInv *v, uint8_t accessory) { return v->acc[0] == accessory || v->acc[1] == accessory; }

bool OwInvWear(OwInv *v, uint8_t accessory) {
  int free = !v->acc[0] ? 0 : !v->acc[1] ? 1 : -1;
  if (free < 0 || OwWears(v, accessory)) return OwInvAdd(v, accessory);
  v->acc[free] = accessory;
  return true;
}

void OwInvCursor(OwInv *v, int dx, int dy) {
  if (v->cursor >= 32) {
    if (dy) v->cursor = dy > 0 ? 0 : 24;
    else v->cursor = 32 + (v->cursor - 32 + dx + kOwGearCells) % kOwGearCells;
    return;
  }
  if (dy > 0 && v->cursor / 8 == 3) {  // Down from the last row goes to the equip cell.
    v->cursor = 32;
    return;
  }
  v->cursor = ((v->cursor / 8 + dy + 4) % 4) * 8 + (v->cursor % 8 + dx + 8) % 8;
}

void OwInvPick(OwInv *v) {
  if (v->cursor >= 32) {
    uint8_t *const slots[kOwGearCells] = {&v->equip, &v->helm, &v->vest, &v->acc[0], &v->acc[1]};
    static const uint8_t kinds[kOwGearCells] = {kKindPowerUp, kKindHelm, kKindVest, kKindAccessory, kKindAccessory};
    int cell = v->cursor - 32;
    uint8_t *slot = slots[cell];
    if (v->hcount && (v->hcount != 1 || OwItem(v->hitem)->kind != kinds[cell])) return;
    if (v->hcount && cell >= 3 && v->acc[cell == 3] == v->hitem) return;
    uint8_t old = *slot;
    *slot = v->hitem;
    v->hitem = old;
    v->hcount = old != 0;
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

int OwListMove(int cursor, int dy, int count) {
  if (!count) return 0;
  if (cursor >= count) cursor = count - 1;
  return (cursor + dy + count) % count;
}

void OwInvRecipeMove(OwInv *v, int dy) {
  if (!dy) return;
  uint8_t list[256];
  int row = 0, n = OwPackList(v, list, &row);
  if (dy == kPackRows || dy == -kPackRows) {
    int pages = (n + kPackRows - 1) / kPackRows;
    row = OwListMove(row / kPackRows, dy / kPackRows, pages) * kPackRows + row % kPackRows;
    if (row >= n) row = n - 1;
  } else row = OwListMove(row, dy, n);
  v->rcursor = list[row];
}

bool OwInvCraftPick(OwInv *v, uint8_t stations) {
  return v->rcursor < kOwRecipeCount && OwRecipeVisible(kOwRecipes[v->rcursor].out) &&
         OwCraft(v, &kOwRecipes[v->rcursor], stations);
}

int OwPackItem(const OwInv *v, int cell) {
  const uint8_t gear[] = {v->equip, v->helm, v->vest, v->acc[0], v->acc[1]};
  return cell < kOwSlots ? v->item[cell] : gear[cell - kOwSlots];
}

// Picking a stack only records an intent. Closing keeps the actual stack in place.
void OwPackHold(OwInv *v, const OwPack *p) {
  int slot = p->amount ? p->source : v->cursor;
  if (slot >= kOwSlots || !v->item[slot] || OwItem(v->item[slot])->kind == kKindKey) return;
  if (p->amount && (v->item[slot] != p->item || v->count[slot] != p->count)) return;
  OwInvSelect(v, slot);
}

void OwPackCancel(OwPack *p) {
  p->source = p->item = p->count = p->amount = p->splitting = 0;
}

static int PackCount(const OwInv *v, int i) {
  return i < kOwSlots ? v->count[i] : !!OwPackItem(v, i);
}

void OwPackPick(OwInv *v, OwPack *p) {
  int dst = v->cursor;
  if (!p->amount) {
    int id = OwPackItem(v, dst);
    if (!id || OwItem(id)->kind == kKindKey) return;
    p->source = dst;
    p->item = id;
    p->amount = p->count = PackCount(v, dst);
    return;
  }
  if (p->splitting) {
    p->splitting = 0;
    return;
  }
  int src = p->source, amount = p->amount;
  bool valid = OwPackItem(v, src) == p->item && PackCount(v, src) == p->count;
  OwPackCancel(p);
  if (!valid || src == dst) return;
  // Try both sides of a swap on a copy. Gear kind and uniqueness checks
  // apply on the return trip too. A partial stack can only merge.
  OwInv next = *v;
  next.cursor = src;
  OwInvPick(&next);
  int rest = next.hcount - amount;
  if (rest && OwPackItem(v, dst) && OwPackItem(v, dst) != next.hitem) return;
  next.hcount = amount;
  next.cursor = dst;
  OwInvPick(&next);
  if (rest) {
    if (next.hcount && next.hitem != v->item[src]) return;
    next.hitem = v->item[src];
    next.hcount += rest;
  }
  if (next.hcount) {
    next.cursor = src;
    OwInvPick(&next);
  }
  if (!next.hcount) {
    next.cursor = dst;
    if (v->hand && next.item[v->hand] != v->item[v->hand]) next.hand = 0;
    *v = next;
  }
}

void OwPackSplit(OwInv *v, OwPack *p, int command) {
  if (!p->amount) OwPackPick(v, p);
  if (p->count < 2) {
    OwPackCancel(p);
    return;
  }
  p->splitting = 1;
  if (command == kPackOne) p->amount = 1;
  else if (command == kPackLess) p->amount -= p->amount > 1;
  else if (command == kPackMore) p->amount += p->amount + 1 < p->count;
  else p->amount = p->count / 2;
}

void OwPackQuick(OwInv *v, OwPack *p) {
  int src = p->amount ? p->source : v->cursor;
  int remaining = p->amount ? p->amount : PackCount(v, src);
  bool stale = p->amount && (OwPackItem(v, src) != p->item || PackCount(v, src) != p->count);
  OwPackCancel(p);
  if (stale || src >= kOwSlots || !v->item[src] || OwItem(v->item[src])->kind == kKindKey) return;
  int start = src < kOwHotbar ? kOwHotbar : 0, end = start ? kOwSlots : kOwHotbar;
  for (int empty = 0; empty <= 1; empty++)
    for (int i = start; i < end && remaining; i++) {
      if (empty ? v->item[i] != 0 : v->item[i] != v->item[src]) continue;
      int room = OwItem(v->item[src])->max_stack - v->count[i];
      if (room <= 0) continue;
      int n = room < remaining ? room : remaining;
      remaining -= n;
      v->item[i] = v->item[src];
      v->count[i] += n;
      v->count[src] -= n;
      if (!v->count[src]) {
        v->item[src] = 0;
        if (v->hand == src) v->hand = 0;
      }
    }
}

int OwPackList(const OwInv *v, uint8_t *list, int *row) {
  int station = kOwRecipes[v->rcursor].station, n = 0;
  for (int i = 0; i < kOwRecipeCount; i++)
    if (kOwRecipes[i].station == station) {
      if (i == v->rcursor) *row = n;
      list[n++] = i;
    }
  return n;
}

// Pointer rows are global recipe IDs and may arrive after a menu change.
bool OwPackSelectRecipe(OwInv *v, int recipe) {
  if ((unsigned)recipe >= kOwRecipeCount || kOwRecipes[recipe].station != kOwRecipes[v->rcursor].station)
    return false;
  v->rcursor = recipe;
  return true;
}

void OwPackStation(OwInv *v, OwPack *p, int station) {
  p->recipe[kOwRecipes[v->rcursor].station] = v->rcursor + 1;
  if (p->recipe[station]) {
    v->rcursor = p->recipe[station] - 1;
    return;
  }
  for (int i = 0; i < kOwRecipeCount; i++)
    if (kOwRecipes[i].station == station) {
      v->rcursor = i;
      return;
    }
}
