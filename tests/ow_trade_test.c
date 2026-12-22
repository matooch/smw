#include "test.h"
#include "ow_items.h"
#include "ow_trade.h"
#include <string.h>

static OwDialogue dialogue;
static OwMarket market = {&dialogue};

static void TestSmith(void) {
  OwUpgrade list[kOwSlots];
  OwTalk t = {.line = kOwUpgrade};
  OwInv v = {0};
  uint32_t coins = 40;
  v.item[0] = kOwItemHammer;
  v.item[1] = 75;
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
  OwTradeInput(&t, 1, &v, &coins, 1, -1, true, false, market);
  CHECK(t.line == kOwUpgrade && t.cursor == 1 && coins == 40 && !memcmp(&before, &v, sizeof(v)));
  v.item[30] = 33;
  v.count[30] = 2;
  before = v;
  coins = 39;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(coins == 39 && !memcmp(&before, &v, sizeof(v)));
  coins = 40;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(!coins && v.item[31] == 49 && v.count[31] == 1 && v.item[5] == kOwItemCopperPick);
  CHECK(!v.item[30] && !v.count[30] && v.item[3] == 33 && v.count[3] == 1);
  const int tools[] = {kOwItemCopperSword, kOwItemCopperShovel, kOwItemCopperAxe, kOwItemCopperPick};
  for (int i = 0; i < 4; i++) {
    v.item[31] = tools[i];
    coins = 280;
    for (int tier = 2; tier <= 5; tier++) {
      v.item[30] = tier == 5 ? 71 : 31 + tier;
      v.count[30] = 3;
      CHECK(OwUpgrades(&v, list) == 2 && list[1].price == 20 * tier);
      OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
      CHECK(v.item[31] == (tier == 5 ? 72 + i : tools[i] + tier - 1) && !v.count[30]);
    }
    CHECK(!coins && !t.cursor && OwUpgrades(&v, list) == 1);
    t.cursor = 1;
  }
}

static void Run(void) {
  TestSmith();
  for (int keys = 0; keys <= 7; keys++) {
    bool gear = false, power = false;
    for (int npc = 0; npc < 64; npc++) {
      OwOffers o = OwTradeOffers(1, npc, &(OwInv){0}, (1 << keys) - 1);
      for (int i = 0; i < o.buys; i++) {
        int id = o.stock[i];
        if (id == 17 || id == 18) power = true;
        if (id >= 36 && id <= 51) {
          gear = true;
          CHECK(OwItem(id)->tool_tier == 1 + keys / 2);
        }
        if (id >= 76 && id <= 85) CHECK((id - 76) % 5 == keys / 2);
        CHECK(id < 71 || id > 75);
      }
    }
    CHECK(gear && power == (keys >= 4));
  }
  for (int i = 0; i <= 255; i++) {
    int price = OwPrice(i, false, false);
    CHECK((price > 0) == (OwItem(i)->kind != kKindNone && OwItem(i)->kind != kKindKey && i != kOwBedrock && i != kOwStrongholdKey && (i < 132 || i == kOwItemWoodPick) && i != 124 && i != 125));
    CHECK(price >= 2 * OwPrice(i, true, false));
  }
  CHECK(OwPrice(kOwDirt, false, false) == 2);
  CHECK(OwPrice(kOwItemGoldPick, true, false) == 300);

  OwInv v = {0};
  int sizes = 0;
  bool sword = false, bomb = false;
  for (int npc = 0; npc < 64; npc++) {
    OwOffers a = OwTradeOffers(1234, npc, &v, 0);
    OwOffers b = OwTradeOffers(1234, npc, &v, 0);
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

  CHECK(OwPrice(kOwItemGoldPick, false, true) == 540);
  CHECK(OwPrice(kOwItemGoldPick, true, true) == 300);
  OwTalk t = {0, kOwBuy, 0};
  OwOffers o = OwTradeOffers(1, t.npc, &v, 0);
  OwTradeInput(&t, 1, &v, &(uint32_t){0}, 0, -1, false, false, market);
  CHECK(t.cursor == o.buys - 1);
  uint8_t item = o.stock[t.cursor];
  uint32_t price = OwPrice(item, false, false), coins = price - 1;
  OwInv before = v;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(coins == price - 1 && !memcmp(&before, &v, sizeof(v)));

  memset(v.item, kOwDirt, sizeof(v.item));
  memset(v.count, kOwMaxStack, sizeof(v.count));
  before = v;
  coins = price;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(coins == price && !memcmp(&before, &v, sizeof(v)));

  v = (OwInv){0};
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(!coins && v.item[0] == item && v.count[0] == 1);
  item = v.item[0] = kMatSilver;
  price = 16;
  coins = UINT32_MAX;
  OwTradeInput(&t, 1, &v, &coins, 1, 0, true, false, market);
  CHECK(t.line == kOwSell && !t.cursor && coins == UINT32_MAX && v.count[0] == 1);
  coins = 0;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(coins == price / 2 && !v.item[0] && !v.count[0]);
  OwTradeInput(&t, 1, &v, &coins, 0, 1, true, false, market);
  CHECK(coins == price / 2 && !t.cursor);
  v.item[31] = kOwStone;
  v.count[31] = 2;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(v.count[31] == 2 && coins == price / 2);
  CHECK(OwPurseLeft(market, 0) == 92);
  v.item[31] = 75;
  v.count[31] = 1;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, false, market);
  CHECK(v.count[31] && coins == 8);
  market.player = 1;
  CHECK(OwPurseLeft(market, 0) == 100);
  market.player = 0;
  market.day++;
  market.keys = 0x55;
  CHECK(OwPurseLeft(market, 0) == 260);
}
TEST_MAIN(Run())
