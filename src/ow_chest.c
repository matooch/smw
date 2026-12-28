#include <stddef.h>
#include "ow_chest.h"
#include "ow_egg.h"
#include "ow_items.h"
#include "ow_rng.h"
#include "ow_yoshi.h"

bool OwChestAccess(const OwClaims *claims, int player, uint64_t seed, int x, int y) {
  OwVillage v = OwVillageAt(seed, x);
  if (!v.count || y != v.floor - 1) return true;  // Outposts have no claims.
  for (int p = 0; p < kOwPlayers; p++)
    if (p != player && OwCanBuild(claims, p, &v, x, y))
      return false;
  return true;
}

static OwChest Roll(uint64_t seed, int x, int y) {
  static const uint8_t common[] = {kChestCoins, kMatCopper, kMatIron, kMatSilver, 32, 33, kOwItemTorch};
  OwChest c = {.x = x, .y = y};
  OwRng rng;
  OwRngSeed(&rng, OwHash3(seed + 131, x, y));
  int n = 2 + OwRngRange(&rng, 3);
  for (int i = 0; i < n; i++) {
    int r = OwRngRange(&rng, 32);
    c.item[i] = r < 2 ? (r ? kOwItemBomb : kOwItemCopperPick) : common[OwRngRange(&rng, sizeof(common))];
    c.count[i] = r < 2 ? 1 : 2 + OwRngRange(&rng, 5);
  }
  if (y == OwSurface2(seed, x) - 1 && OwColumnVariant(seed, x) == kVariantSnow &&
      !(OwHash3(seed + 163, x, y) & 3))
    c.item[n] = 125, c.count[n] = 1;
  int ex, ey;  // Ticket 171a: an egg in one chest of eight below ground, and in the one every world has.
  if ((y > OwSurface2(seed, x) && !(OwHash3(seed + 171, x, y) & 7)) || (OwEggChest(seed, &ex, &ey) && x == ex && y == ey))
    c.item[n] = kYoshiSpottedEgg, c.count[n] = 1;
  return c;
}

bool OwChestPlace(OwChestTable *t, int x, int y) {
  if (t->used == kChestMax) return false;
  for (uint32_t i = 0; i < t->used; i++)
    if (t->entries[i].x == x && t->entries[i].y == y) return false;
  t->entries[t->used++] = (OwChest){.x = x, .y = y};
  return true;
}

OwChest *OwChestOpen(OwChestTable *t, uint64_t seed, int x, int y) {
  for (uint32_t i = 0; i < t->used; i++)
    if (t->entries[i].x == x && t->entries[i].y == y) return &t->entries[i];
  if (t->used == kChestMax) return NULL;  // Never evict emptied chests.
  OwChest *c = &t->entries[t->used++];
  *c = Roll(seed, x, y);
  return c;
}

void OwChestMove(OwChest *c, OwInv *v, uint32_t *coins, int side, int row) {
  uint8_t *id = &(side ? v->item : c->item)[row];
  uint8_t *n = &(side ? v->count : c->count)[row];
  if (!*n || OwItem(*id)->kind == kKindKey) return;
  if (!side) {
    if (*id == kChestCoins) {
      while (*n && *coins < UINT32_MAX) (*coins)++, (*n)--;
    } else {
      while (*n && OwInvAdd(v, *id)) (*n)--;
    }
  } else {
    // Merge before filling gaps, preserving anything that doesn't fit.
    for (int pass = 0; pass < 2; pass++)
      for (int i = 0; i < kChestSlots && *n; i++) {
        if (c->item[i] != (pass ? 0 : *id)) continue;
        int room = OwItem(*id)->max_stack - c->count[i];
        int moved = room < *n ? room : *n;
        c->item[i] = *id;
        c->count[i] += moved;
        *n -= moved;
      }
  }
  if (!*n) {
    *id = 0;
    if (side && v->hand == row) v->hand = 0;
  }
}

void OwChestMine(OwChests *s, OwInv *v, uint32_t *coins, uint64_t seed, int x, int y) {
  OwChestTable *t = &s->table;
  OwChest temp;
  OwChest *c = OwChestOpen(t, seed, x, y);
  if (!c) {
    temp = Roll(seed, x, y);
    c = &temp;
  }
  if (v) for (int i = 0; i < kChestSlots; i++) OwChestMove(c, v, coins, 0, i);
  if (c == &temp) return;
  // The mined tile is now an edit. Compact and fix any other open menus.
  for (int p = 0; p < kOwPlayers; p++) {
    OwChestMenu *m = &s->menu[p];
    if (m->index == c - t->entries + 1) *m = (OwChestMenu){0};
    else if (m->index == t->used) m->index = c - t->entries + 1;
  }
  *c = t->entries[--t->used];
  t->entries[t->used] = (OwChest){0};
}
