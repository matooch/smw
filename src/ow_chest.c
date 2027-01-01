#include <stddef.h>
#include "ow_chest.h"
#include "ow_landmark.h"
#include "ow_egg.h"
#include "ow_items.h"
#include "ow_rng.h"
#include "ow_trove.h"
#include "ow_yoshi.h"

bool OwChestAccess(const OwClaims *claims, int player, uint64_t seed, int x, int y) {
  OwVillage v = OwVillageAt(seed, x);
  return OwCanBuild(claims, player, &v, x, y);
}

static OwChest Roll(uint64_t seed, int x, int y, const OwInv *inv) {
  static const uint8_t common[] = {kChestCoins, kMatCopper, kMatIron, kMatSilver, 32, 33, kOwItemTorch};
  OwChest c = {.x = x, .y = y};
  if (OwWorldRules() & kOwLandmarks) {
    enum { berries = 110, treeSeed = 122, fireSeed = 124 };
    OwLandmark a = OwLandmarkAt(seed, x, y, kMatChest);
    if (a.kind == kTower) return (OwChest){x, y, {treeSeed, fireSeed}, {6, 2}};
    if (a.kind == kCamp) return (OwChest){x, y, {kOwTorch, kMatIron}, {12, 5}};
    enum { novaBar = 71, wing = 92, pearl = 97, cloud = 98, iceSeed = 125 };
    if (a.kind == kGiant) return (OwChest){x, y, {iceSeed, pearl}, {1, 1}};
    if (a.kind == kKite) return (OwChest){x, y, {cloud, wing}, {8, 4}};
    if (a.kind == kForge) return (OwChest){x, y, {novaBar}, {2}};
    if (a.kind == kElder) {
      if (OwHash3(seed + 271, x, y) % 3 == 0) return (OwChest){x, y, {kYoshiSpottedEgg}, {1}};
      return (OwChest){x, y, {treeSeed, berries}, {4, 8}};
    }
    if (a.kind == kCaravan) {
      if (x < a.x) return (OwChest){x, y, {kChestCoins, berries}, {20, 6}};
      if (x > a.x) return (OwChest){x, y, {kMatCopper, kMatRope}, {5, 8}};
      int pick = kOwItemWoodPick;
      for (int i = 0; inv && i < kOwSlots; i++) {
        const OwItemDef *item = OwItem(inv->item[i]);
        if (inv->count[i] && item->tool.dig_kind == kDigPick && item->tool_tier > OwItem(pick)->tool_tier)
          pick = inv->item[i];
      }
      return (OwChest){x, y, {pick}, {1}};
    }
  }
  if (OwTroveAt(seed, x, y)) return OwTroveLoot(seed, x, y);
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
  return OwChestOpenFor(t, seed, x, y, NULL);
}

OwChest *OwChestOpenFor(OwChestTable *t, uint64_t seed, int x, int y, const OwInv *inv) {
  for (uint32_t i = 0; i < t->used; i++)
    if (t->entries[i].x == x && t->entries[i].y == y) return &t->entries[i];
  if (t->used == kChestMax) return NULL;  // Never evict emptied chests.
  // Nearly full: a scattered chest must be broken open, which needs no entry, so that players can still place theirs.
  if (t->used >= kChestMax - kTroveSpare && OwTroveAt(seed, x, y)) return NULL;
  OwChest *c = &t->entries[t->used++];
  *c = Roll(seed, x, y, inv);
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

void OwChestNavigate(OwChestMenu *m, int dx, int dy) {
  enum { rows = 1 + kOwSlots / kChestCols };
  int x = (m->row % kChestCols + dx + kChestCols) % kChestCols;
  int y = (m->side + m->row / kChestCols + dy + rows) % rows;
  m->side = y != 0;
  m->row = x + (y ? y - 1 : 0) * kChestCols;
}

int OwChestStackSimilar(OwChest *c, OwInv *v) {
  int moved = 0;
  for (int i = 0; i < kOwSlots; i++) {
    int id = v->item[i], before = v->count[i];
    if (!before || OwItem(id)->max_stack <= 1) continue;
    for (int j = 0; j < kChestSlots; j++) {
      if (c->item[j] != id || !c->count[j]) continue;
      // Deposits only add already-present types, so the set stays fixed.
      OwChestMove(c, v, NULL, 1, i);
      moved += before - v->count[i];
      break;
    }
  }
  return moved;
}

void OwChestMine(OwChests *s, OwInv *v, uint32_t *coins, uint64_t seed, int x, int y) {
  OwChestTable *t = &s->table;
  OwChest temp;
  OwChest *c = OwChestOpenFor(t, seed, x, y, v);
  if (!c) {
    temp = Roll(seed, x, y, v);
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
