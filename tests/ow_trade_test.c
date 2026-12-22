#include "test.h"
#include "ow_items.h"
#include "ow_trade.h"
#include <string.h>

static void Run(void) {
  for (int i = 0; i <= 255; i++) {
    int price = OwPrice(i, false, false);
    CHECK((price > 0) == (OwItem(i)->kind != kKindNone && i != kOwBedrock));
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
