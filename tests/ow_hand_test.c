#include "test.h"
#include "ow_chest.h"
#include "ow_pack.h"
#include "ow_satchel.h"
#include "ow_trade.h"

static void HoldAndPlace(void) {
  OwInv v = {.selected = 3, .cursor = 31, .item = {[3] = kMatDirt, [31] = kMatFurnace}, .count = {[3] = 4, [31] = 2}};
  OwPack pack = {0};
  OwPackPick(&v, &pack);
  v.cursor = 3;
  OwPackHold(&v, &pack);
  OwPackCancel(&pack);
  CHECK(OwHandSlot(&v) == 31 && OwInvCount(&v, kMatFurnace) == 2);
  CHECK(OwInvTakeSelected(&v) && OwInvSelectedItem(&v) == kMatFurnace && v.count[31] == 1);
  CHECK(OwInvTakeSelected(&v) && !v.item[31] && !v.count[31]);
  CHECK(OwHandSlot(&v) == 3 && OwInvSelectedItem(&v) == kMatDirt && v.count[3] == 4);
  CHECK(OwStationIndex(kMatVillageBench) == kStationBench);
  for (int i = 1; i < kStationCount; i++) {
    int item = OwStationBlock(i);
    CHECK(OwItemIsBlock(item) && OwStationIndex(item) == i);
    OwPackStation(&v, &pack, i);
    CHECK(kOwRecipes[v.rcursor].station == i);
  }
}

static void SwapAndDrop(void) {
  OwInv v = {.cursor = 8, .item = {kMatDirt, [8] = kMatBench, [9] = kMatStone}, .count = {1, [8] = 3, [9] = 7}};
  OwPack pack = {0};
  OwPackHold(&v, &pack);
  CHECK(OwHandSlot(&v) == 8);
  OwInvSelect(&v, 0);
  CHECK(!v.hand && OwInvSelectedItem(&v) == kMatDirt);
  OwPackHold(&v, &pack);
  OwPackPick(&v, &pack);
  v.cursor = 9;
  OwPackPick(&v, &pack);
  CHECK(!v.hand && v.item[8] == kMatStone && v.count[8] == 7 && v.item[9] == kMatBench && v.count[9] == 3);
  OwSatchels bags = {0};
  OwPackHold(&v, &pack);
  CHECK(OwDrop(&bags, &v, 0, 0, 0, 0, false) == 1 && !v.hand && v.count[9] == 2);
  OwPackHold(&v, &pack);
  CHECK(OwDrop(&bags, &v, 0, 0, 0, 1, true) == 2 && !v.hand && !v.count[9]);
  CHECK(OwCollect(&bags, &v, 0, 0, 0, 60) == 3 && OwInvCount(&v, kMatBench) == 3);
  OwChest chest = {0};
  uint32_t coins = 0;
  OwInvSelect(&v, 8);
  OwChestMove(&chest, &v, &coins, 1, 8);
  CHECK(!v.hand && chest.count[0] == 7 && !v.item[8]);
}

static void SpendAndDie(void) {
  OwInv v = {.item = {[8] = kMatCopper}, .count = {[8] = 5}};
  OwPack pack = {0};
  OwInvSelect(&v, 8);
  OwPackStation(&v, &pack, kStationFurnace);
  CHECK(!OwInvCraftPick(&v, 0) && v.hand == 8 && v.count[8] == 5);
  CHECK(OwInvCraftPick(&v, 1 << kStationFurnace) && !v.hand && v.count[8] == 2 && OwInvCount(&v, 32) == 1);
  OwTalk talk = {.line = kOwSell, .cursor = 1};
  OwDialogue dialogue = {0};
  uint32_t coins = 0;
  OwInvSelect(&v, 8);
  OwTradeInput(&talk, 1, &v, &coins, 0, 0, true, 0, (OwMarket){&dialogue});
  CHECK(!v.hand && coins && v.count[8] == 1);
  OwSatchels bags = {0};
  OwInvSelect(&v, 8);
  bags.difficulty = kDeathEasy;
  OwDeathLoss(&bags, &v, 0, 0, 0, 0, 0);
  CHECK(!v.hand && v.count[8] == 1 && !bags.used);
  bags.difficulty = kDeathNormal;
  OwInvSelect(&v, 8);
  OwDeathLoss(&bags, &v, 0, 0, 0, 0, 0);
  CHECK(!v.hand && !v.count[8] && bags.used == 1 && bags.bag[0].item[8] == kMatCopper && bags.bag[0].count[8] == 1);
}

TEST_MAIN(HoldAndPlace(); SwapAndDrop(); SpendAndDie();)
