#include "test.h"
#include "ow_items.h"
#include "ow_trade.h"
#include <string.h>

static void TestSmith(void) {
  OwUpgrade list[kOwSlots];
  OwTalk t = {.line = kOwUpgrade};
  OwInv v = {0};
  uint32_t coins = 40;
  v.item[0] = kOwItemHammer;
  v.item[1] = kOwItemGoldPick;
  v.item[2] = kMatGold;
  v.count[0] = v.count[1] = v.count[2] = 1;
  CHECK(!OwUpgrades(&v, list));
  v.item[5] = v.item[31] = kOwItemCopperPick;
  v.count[5] = v.count[31] = 1;
  v.item[3] = 33;
  v.count[3] = 2;
  CHECK(OwUpgrades(&v, list) == 2 && list[1].slot == 31);
  CHECK(list[1].result == 49 && list[1].bar == 33 && list[1].price == 40);
  OwInv before = v;
  OwTradeInput(&t, 1, &v, &coins, 1, -1, true, false);
  CHECK(t.line == kOwUpgrade && t.cursor == 1 && coins == 40 && !memcmp(&before, &v, sizeof(v)));
  v.item[30] = 33;
  v.count[30] = 2;
  before = v;
  coins = 39;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(coins == 39 && !memcmp(&before, &v, sizeof(v)));
  coins = 40;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(!coins && v.item[31] == 49 && v.count[31] == 1 && v.item[5] == kOwItemCopperPick);
  CHECK(!v.item[30] && !v.count[30] && v.item[3] == 33 && v.count[3] == 1);
  const int tools[] = {kOwItemCopperSword, kOwItemCopperShovel, kOwItemCopperAxe, kOwItemCopperPick};
  for (int i = 0; i < 4; i++) {
    v.item[31] = tools[i];
    coins = 180;
    for (int tier = 2; tier <= 4; tier++) {
      v.item[30] = 31 + tier;
      v.count[30] = 3;
      CHECK(OwUpgrades(&v, list) == 2 && list[1].price == 20 * tier);
      OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
      CHECK(v.item[31] == tools[i] + tier - 1 && !v.count[30]);
    }
    CHECK(!coins && !t.cursor && OwUpgrades(&v, list) == 1);
    t.cursor = 1;
  }
}

static void Run(void) {
  TestSmith();
  for (int i = 0; i <= 255; i++) {
    int price = OwPrice(i, false, false);
    CHECK((price > 0) == (OwItem(i)->kind != kKindNone && OwItem(i)->kind != kKindKey && i != kOwBedrock && i != kOwStrongholdKey));
    CHECK(price == 2 * OwPrice(i, true, false));
  }
  CHECK(OwPrice(kOwDirt, false, false) == 2);
  CHECK(OwPrice(kOwItemGoldPick, true, false) == 60);

  OwInv v = {0};
  int sizes = 0;
  bool sword = false, bomb = false;
  for (int npc = 0; npc < 64; npc++) {
    OwOffers a = OwTradeOffers(1234, npc, &v);
    OwOffers b = OwTradeOffers(1234, npc, &v);
    CHECK(a.buys >= 4 && a.buys <= 6 && a.buys == b.buys);
    sizes |= 1 << a.buys;
    for (int i = 0; i < a.buys; i++) {
      bomb |= a.stock[i] == kOwItemBomb;
      sword |= a.stock[i] == kOwItemCopperSword;
      CHECK(a.stock[i] == b.stock[i] && OwPrice(a.stock[i], false, false));
      for (int j = 0; j < i; j++)
        CHECK(a.stock[i] != a.stock[j]);
    }
  }
  CHECK(sword && bomb);
  CHECK(sizes == 0x70);

  CHECK(OwPrice(kOwItemGoldPick, false, true) == 108);
  CHECK(OwPrice(kOwItemGoldPick, true, true) == 60);
  OwTalk t = {0, kOwBuy, 0};
  OwOffers o = OwTradeOffers(1, t.npc, &v);
  OwTradeInput(&t, 1, &v, &(uint32_t){0}, 0, -1, false, false);
  CHECK(t.cursor == o.buys - 1);
  uint8_t item = o.stock[t.cursor];
  uint32_t price = OwPrice(item, false, false), coins = price - 1;
  OwInv before = v;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(coins == price - 1 && !memcmp(&before, &v, sizeof(v)));

  memset(v.item, kOwDirt, sizeof(v.item));
  memset(v.count, kOwMaxStack, sizeof(v.count));
  before = v;
  coins = price;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(coins == price && !memcmp(&before, &v, sizeof(v)));

  v = (OwInv){0};
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(!coins && v.item[0] == item && v.count[0] == 1);
  coins = UINT32_MAX;
  OwTradeInput(&t, 1, &v, &coins, 1, 0, true, false);
  CHECK(t.line == kOwSell && !t.cursor && coins == UINT32_MAX && v.count[0] == 1);
  coins = 0;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(coins == price / 2 && !v.item[0] && !v.count[0]);
  OwTradeInput(&t, 1, &v, &coins, 0, 1, true, false);
  CHECK(coins == price / 2 && !t.cursor);
  v.item[31] = kOwStone;
  v.count[31] = 2;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false);
  CHECK(v.count[31] == 1 && coins == price / 2 + 2);
}
TEST_MAIN(Run())
