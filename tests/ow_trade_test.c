#include "test.h"
#include "ow_items.h"
#include "ow_trade.h"
#include "ow_people.h"
#include <string.h>

static OwDialogue dialogue;
static OwMarket market = {&dialogue};

static void TestPeopleLayout(void) {
  for (int compact = 0; compact <= 1; compact++) {
    OwHudRect b = OwPackBounds(398, 3, compact), hits[256] = {0};
    hits[1] = OwPeopleRow(b, 0, 0, false);
    hits[9] = OwPeopleRow(b, 1, 0, false);
    hits[2] = OwPeopleRow(b, 0, 1, false);
    int x = hits[1].x, y = hits[1].y;
    CHECK(OwPackHit(hits, x, y) == 1 && OwPackHit(hits, x, y + 15) == 1);
    CHECK(!OwPackHit(hits, x, y + 16) && !OwPackHit(hits, x + hits[1].w, y));
    CHECK(OwPackHit(hits, x, y + 18) == 2 && OwPackHit(hits, hits[9].x, y) == 9);
    hits[1] = OwPeopleRow(b, 0, 0, true);
    CHECK(OwPackHit(hits, b.x + b.w - 7, y) == 1);
    CHECK(!OwPackHit(hits, b.x + b.w - 6, y));
  }
  OwInv v = {0};
  v.item[0] = v.item[31] = kOwItemCopperPick;
  v.count[0] = v.count[31] = 1;
  OwTalk t = {.line = kOwBuy};
  uint32_t coins = 50;
  OwTradeInput(&t, 1, &v, &coins, 1, 0, false, 0, market);
  CHECK(t.line == kOwSell && !t.cursor);
  OwTradeInput(&t, 1, &v, &coins, 0, -1, false, 0, market);
  CHECK(t.cursor == 1 && OwPeopleStart(t.cursor, 1) == 1);
  OwTradeInput(&t, 1, &v, &coins, 0, 1, false, 0, market);
  CHECK(!t.cursor && !OwPeopleStart(t.cursor, 6));
  OwTradeInput(&t, 1, &v, &coins, -1, 0, false, 0, market);
  CHECK(t.line == kOwBuy && coins == 50 && v.count[31] == 1);
}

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
  OwTradeInput(&t, 1, &v, &coins, 1, -1, true, 0, market);
  CHECK(t.line == kOwUpgrade && t.cursor == 1 && coins == 40 && !memcmp(&before, &v, sizeof(v)));
  v.item[30] = 33;
  v.count[30] = 2;
  before = v;
  coins = 39;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(coins == 39 && !memcmp(&before, &v, sizeof(v)));
  coins = 40;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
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
      OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
      CHECK(v.item[31] == (tier == 5 ? 72 + i : tools[i] + tier - 1) && !v.count[30]);
    }
    CHECK(!coins && !t.cursor && OwUpgrades(&v, list) == 1);
    t.cursor = 1;
  }
}

// Ticket 234: trust opens goods, upgrades and discounts. 0 is an older world.
static void TestTrust(void) {
  OwInv v = {0};
  for (uint32_t npc = 0; npc < 50; npc++) {
    OwOffers old = OwTradeOffers(7, npc, &v, 3, 0), two = OwTradeOffers(7, npc, &v, 3, 2), one = OwTradeOffers(7, npc, &v, 3, 1);
    CHECK(!memcmp(&old, &two, sizeof(old)) && one.buys == 3 && !memcmp(one.stock, two.stock, 3));
    OwOffers three = OwTradeOffers(7, npc, &v, 3, 3), four = OwTradeOffers(7, npc, &v, 3, 4), again = OwTradeOffers(7, npc, &v, 3, 4);
    CHECK(!memcmp(&four, &again, sizeof(four)) && three.buys == two.buys && four.buys == two.buys);
    for (int k = 0; k < 4; k++) {  // Never above gold, whatever the keys and the trust.
      OwOffers o = OwTradeOffers(7, npc, &v, (1 << (2 * k + 1)) - 1, 4);
      for (int i = 0; i < o.buys; i++) CHECK(o.stock[i] != 52 && o.stock[i] != 80 + 5 && OwPrice(o.stock[i], false, 0));
    }
  }
  OwUpgrade iron = {0, 37, 33, 40}, nova = {0, 72, 71, 100};
  v.item[0] = 33, v.count[0] = 3;
  CHECK(!OwUpgradeRefusal(&v, 500, iron, 1) && !OwUpgradeRefusal(&v, 500, iron, 0));
  CHECK(!strcmp(OwUpgradeRefusal(&v, 500, nova, 3), "EARN MORE TRUST"));
  CHECK(strcmp(OwUpgradeRefusal(&v, 500, nova, 4), "EARN MORE TRUST") && strcmp(OwUpgradeRefusal(&v, 500, nova, 0), "EARN MORE TRUST"));
  CHECK(OwTrustDiscount(0, 10) == 10 && OwTrustDiscount(3, 10) == 15 && OwTrustDiscount(4, 10) == 20 && OwTrustDiscount(4, 20) == 25);
}

static void Run(void) {
  TestTrust();
  TestPeopleLayout();
  TestSmith();
  for (int keys = 0; keys <= 7; keys++) {
    bool gear = false, power = false;
    for (int npc = 0; npc < 64; npc++) {
      OwOffers o = OwTradeOffers(1, npc, &(OwInv){0}, (1 << keys) - 1, 0);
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
    int price = OwPrice(i, false, 0);
    CHECK((price > 0) == (OwItem(i)->kind != kKindNone && OwItem(i)->kind != kKindKey && i != kOwBedrock && i != kOwStrongholdKey && (i < 132 || i == 141 || i == kOwItemWoodPick || (i >= kOwItemPipe && i != kOwItemLifeHeart)) && i != 124 && i != 125));
    CHECK(price >= 2 * OwPrice(i, true, 0));
  }
  CHECK(OwPrice(141, true, 0) == 90);
  CHECK(OwPrice(kOwDirt, false, 0) == 2);
  CHECK(OwPrice(kOwItemGoldPick, true, 0) == 300);

  OwInv v = {0};
  int sizes = 0;
  bool sword = false, bomb = false;
  for (int npc = 0; npc < 64; npc++) {
    OwOffers a = OwTradeOffers(1234, npc, &v, 0, 0);
    OwOffers b = OwTradeOffers(1234, npc, &v, 0, 0);
    CHECK(a.buys >= 4 && a.buys <= 6 && a.buys == b.buys);
    sizes |= 1 << a.buys;
    for (int i = 0; i < a.buys; i++) {
      bomb |= a.stock[i] == kOwItemBomb;
      sword |= a.stock[i] == kOwItemCopperSword;
      CHECK(a.stock[i] == b.stock[i] && OwPrice(a.stock[i], false, 0));
      for (int j = 0; j < i; j++)
        CHECK(a.stock[i] != a.stock[j]);
    }
  }
  CHECK(sword && bomb);
  CHECK(sizes == 0x70);

  CHECK(OwPrice(kOwItemGoldPick, false, 10) == 540);
  CHECK(OwPrice(kOwItemGoldPick, true, 10) == 300);
  OwTalk t = {0, kOwBuy, 0};
  OwOffers o = OwTradeOffers(1, t.npc, &v, 0, 0);
  OwTradeInput(&t, 1, &v, &(uint32_t){0}, 0, -1, false, 0, market);
  CHECK(t.cursor == o.buys - 1);
  uint8_t item = o.stock[t.cursor];
  uint32_t price = OwPrice(item, false, 0), coins = price - 1;
  OwInv before = v;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(coins == price - 1 && !memcmp(&before, &v, sizeof(v)));

  memset(v.item, kOwDirt, sizeof(v.item));
  memset(v.count, kOwMaxStack, sizeof(v.count));
  before = v;
  coins = price;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(coins == price && !memcmp(&before, &v, sizeof(v)));

  v = (OwInv){0};
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(!coins && v.item[0] == item && v.count[0] == 1);
  item = v.item[0] = kMatSilver;
  price = 16;
  coins = UINT32_MAX;
  OwTradeInput(&t, 1, &v, &coins, 1, 0, true, 0, market);
  CHECK(t.line == kOwSell && !t.cursor && coins == UINT32_MAX && v.count[0] == 1);
  coins = 0;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(coins == price / 2 && !v.item[0] && !v.count[0]);
  OwTradeInput(&t, 1, &v, &coins, 0, 1, true, 0, market);
  CHECK(coins == price / 2 && !t.cursor);
  v.item[31] = kOwStone;
  v.count[31] = 2;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(v.count[31] == 2 && coins == price / 2);
  CHECK(OwPurseLeft(market, 0) == 92);
  v.item[31] = 75;
  v.count[31] = 1;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(v.count[31] && coins == 8);
  market.player = 1;
  CHECK(OwPurseLeft(market, 0) == 100);
  market.player = 0;
  market.day++;
  market.keys = 0x55;
  CHECK(OwPurseLeft(market, 0) == 260);
  v.item[31] = 141;
  OwTradeInput(&t, 1, &v, &coins, 0, 0, true, 0, market);
  CHECK(!v.item[31] && coins == 98 && OwPurseLeft(market, 0) == 170);
}
TEST_MAIN(Run())
