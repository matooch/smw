#include "test.h"
#include "ow_save.h"
#include "ow_pack_layout.h"
#include <string.h>

static void CheckGrid(void) {
  for (int small = 0; small <= 1; small++) {
    OwHudRect b = OwPackBounds(256, 3, small), cells[256] = {0};
    for (int i = 0; i < kChestSlots + kOwSlots; i++) {
      OwHudRect r = cells[i + 1] = OwChestCell(b, i);
      CHECK(r.x >= b.x && r.x + r.w <= b.x + b.w);
      CHECK(r.y >= b.y && r.y + r.h <= b.y + b.h);
      CHECK(OwPackHit(cells, r.x, r.y) == i + 1);
      CHECK(OwPackHit(cells, r.x + r.w - 1, r.y + r.h - 1) == i + 1);
    }
  }
  OwChestMenu m = {0};
  OwChestNavigate(&m, -1, 0);
  CHECK(!m.side && m.row == 7);
  OwChestNavigate(&m, 0, 1);
  CHECK(m.side && m.row == 7);
  OwChestNavigate(&m, 1, 0);
  CHECK(m.side && !m.row);
  OwChestNavigate(&m, 0, -1);
  CHECK(!m.side && !m.row);
  OwChestNavigate(&m, 0, -1);
  CHECK(m.side && m.row == 24);
}

static void CheckStackSimilar(void) {
  OwChest chest = {0};
  OwInv pack = {.item = {kMatStone, kMatWood, kMatDirt, [31] = kMatStone},
                .count = {25, 7, 3, [31] = 4}, .hand = 31};
  CHECK(!OwChestStackSimilar(&chest, &pack));
  chest.item[1] = kMatStone;
  chest.count[1] = 95;
  chest.item[2] = kMatDirt;
  chest.count[2] = 6;
  CHECK(OwChestStackSimilar(&chest, &pack) == 32);
  CHECK(chest.count[1] == 99 && chest.item[0] == kMatStone && chest.count[0] == 25);
  CHECK(chest.count[2] == 9 && pack.item[1] == kMatWood && pack.count[1] == 7);
  CHECK(!pack.hand && !pack.item[0] && !pack.item[31] && !pack.count[2]);
  memset(chest.item, kMatWood, kChestSlots);
  memset(chest.count, 99, kChestSlots);
  chest.count[7] = 97;
  CHECK(OwChestStackSimilar(&chest, &pack) == 2);
  CHECK(chest.count[7] == 99 && pack.count[1] == 5 && !OwChestStackSimilar(&chest, &pack));
  chest.item[0] = pack.item[0] = kOwItemCopperPick;
  chest.count[0] = pack.count[0] = 1;
  chest.item[1] = chest.count[1] = 0;
  pack.item[1] = pack.count[1] = 0;
  CHECK(!OwChestStackSimilar(&chest, &pack) && pack.count[0] == 1);
}

int main(void) {
  CheckGrid();
  CheckStackSimilar();
  OwChests s = {0};
  CHECK(OwChestPlace(&s.table, 1, 2));
  CHECK(!OwChestPlace(&s.table, 1, 2));
  OwChest empty = {.x = 1, .y = 2};
  CHECK(!memcmp(OwChestOpen(&s.table, 1, 1, 2), &empty, sizeof(empty)));
  OwChestMine(&s, NULL, NULL, 1, 1, 2);
  CHECK(!s.table.used);
  s.table.used = kChestMax;
  CHECK(!OwChestPlace(&s.table, 1, 2));
  s.table.used = 0;
  OwSaveData a = {.seed = 1234}, b;
  OwVillage v = OwVillageAt(a.seed, OwNearestVillageStart(a.seed, 0));
  int x = v.houses[0].right - 3, y = v.floor - 1;
  CHECK(OwChestAccess(&a.claims, 1, a.seed, x, y));
  CHECK(OwClaim(&a.claims, 0, &v, x, 0));
  CHECK(!OwChestAccess(&a.claims, 1, a.seed, x, y));
  CHECK(OwChestAccess(&a.claims, 0, a.seed, x, y));
  OwChest *c = OwChestOpen(&s.table, a.seed, x, y);
  OwChestOpen(&a.chests, a.seed, -1, 230);
  OwChest *d = OwChestOpen(&a.chests, a.seed, x, y);
  CHECK(!memcmp(c, d, sizeof(*c)));
  CHECK(c->count[1] && !c->count[4]);
  OwInv inv = {0};
  uint32_t coins = 0;
  for (int i = 0; i < kChestSlots; i++) OwChestMove(d, &inv, &coins, 0, i);
  CHECK(OwChestOpen(&a.chests, a.seed, x, y) == d && !d->count[0]);
  uint8_t bytes[kOwWorldFileMax];
  size_t n = OwSaveSerialise(&a, bytes, sizeof(bytes));
  CHECK(n && !OwSaveParse(bytes, n, a.seed, &b));
  CHECK(!memcmp(&a.chests, &b.chests, sizeof(a.chests)));
  OwSaveFree(&b);
  memset(inv.item, kOwDirt, kOwSlots);
  memset(inv.count, 99, kOwSlots);
  OwChestMove(d, &inv, &coins, 1, 31);
  CHECK(!inv.count[31] && d->count[0] == 99);
  inv.item[31] = kOwDirt;
  inv.count[31] = 98;
  OwChestMove(d, &inv, &coins, 0, 0);
  CHECK(inv.count[31] == 99 && d->count[0] == 98);
  s.table = a.chests;
  s.menu[1].index = 2;
  inv.count[31] = 90;
  OwChestMine(&s, &inv, &coins, a.seed, x, y);
  CHECK(inv.count[31] == 99 && s.table.used == 1 && !s.menu[1].index);
  if (g_fail) return 1;
  puts("ok");
  return 0;
}
