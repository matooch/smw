#include "test.h"
#include "ow_loot.h"
#include "ow_gen2.h"
#include "ow_inv.h"
#include "ow_items.h"
#include "ow_rng.h"
#include "ow_spawn.h"

enum { kKills = 100000 };
static bool Near(int n, int thousandths) {
  int want = kKills / 1000 * thousandths;
  return n > want * 4 / 5 && n < want * 6 / 5;
}

static void Table(int hp, int row, int ore) {
  int got[256] = {0}, coins = 0, nothing = 0;
  for (int i = 0; i < kKills; i++) {  // As in the game: the number of spawns so far and the slot.
    OwLoot l = OwLootRoll(OwHash3(1234 + 277, i, i % 12), hp, row);
    CHECK(!l.item == !l.count && !(l.item && l.coins) && (!l.item || OwItem(l.item)->kind != kKindNone));
    got[l.item] += l.item != 0;
    coins += l.coins != 0;
    nothing += !l.item && !l.coins;
  }
  int power = got[kOwItemCape] + got[kOwItemFlower] + got[kOwItemIceFlower];
  CHECK(Near(got[kOwItemMushroom], 25) && Near(coins, 40) && Near(got[kOwItemTorch], 30) && Near(got[ore], 30));
  CHECK(Near(got[110] + got[111] + got[112] + got[114], 40) && nothing > kKills * 4 / 5);
  if (hp >= kLootTough) CHECK(Near(power, 4) && got[kOwItemCape] && got[kOwItemFlower] && got[kOwItemIceFlower]);
  else CHECK(!power);
}

TEST_MAIN(
  Table(OwEnemyBySprite(kOwSprGoomba)->hp, 120, kMatCoal);
  Table(7, 150, kMatCopper);
  Table(OwEnemyBySprite(kOwSprWiggler)->hp, 200, kMatIron);
  Table(OwEnemyBySprite(kOwSprCharginChuck)->hp, 300, kMatSilver);
  Table(12, 400, kMatGold);
  Table(OwEnemyBySprite(0x1F)->hp, 480, kMatNova);
)
