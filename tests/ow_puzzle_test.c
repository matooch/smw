#include "test.h"
#include "ow_puzzle.h"
#include "ow_items.h"
#include "ow_craft.h"

static void Run(void) {
  OwPuzzle q = {.count = 5, .parts = {
    {2, 5, 0, kPuzzleDoor, 7}, {3, 5, 0, kPuzzleBlock, 7},
    {4, 5, 0, kPuzzleTimed, 7, 2}, {5, 5, 0, kPuzzlePush}, {6, 5, 0, kPuzzleLock},
  }};
  OwPart *door = q.parts, *block = door + 1, *timer = door + 2, *crate = door + 3, *lock = door + 4;
  CHECK(OwPartAt(&q, 2, 4) == door && !OwPartAt(&q, 2, 3));
  OwPuzzleToggle(&q, 0);
  CHECK(OwPartSolid(&q, door) && !OwPartSolid(&q, block) && !OwPartSolid(&q, timer));
  OwPuzzleToggle(&q, 7);
  CHECK(q.channels == 129 && !OwPartSolid(&q, door) && OwPartSolid(&q, block));
  CHECK(timer->remaining == 120);
  OwPuzzleToggle(&q, 7);
  CHECK(q.channels == 1 && OwPartSolid(&q, door) && !OwPartSolid(&q, block));
  for (int i = 1; i < 120; i++) CHECK(!OwPuzzleTick(timer));
  CHECK(OwPartSolid(&q, timer) && OwPuzzleTick(timer));
  CHECK(!OwPartSolid(&q, timer) && !OwPuzzleTick(timer));
  CHECK(!OwPuzzleMove(&q, crate, -1, 0, kMatAir, false));  // Reserved timer cell.
  CHECK(OwPuzzleMove(&q, crate, 0, 1, kMatAir, false));
  CHECK(!OwPuzzleMove(&q, crate, 0, 1, kMatStone, false));
  CHECK(!OwPuzzleMove(&q, crate, 1, 0, kMatCastleStone, false));
  CHECK(!OwPuzzleMove(&q, crate, -1, 0, kMatAir, true));
  CHECK(!OwPuzzleMove(&q, crate, 2, 0, kMatAir, false));
  CHECK(crate->x == 5 && crate->y == 6);
  CHECK(OwPuzzleMove(&q, crate, 1, 0, kMatAir, false) && crate->x == 6);

  OwInv inv = {0};
  CHECK(!OwPuzzleUnlock(lock, &inv) && OwPartSolid(&q, lock));
  CHECK(OwInvAdd(&inv, kOwStrongholdKey) && OwInvAdd(&inv, kOwStrongholdKey));
  CHECK(OwPuzzleUnlock(lock, &inv));
  OwPuzzleToggle(&q, 7);
  CHECK(timer->remaining == 120 && !OwPartSolid(&q, lock));
  CHECK(!OwPuzzleUnlock(lock, &inv) && OwInvCount(&inv, kOwStrongholdKey) == 1);
}
TEST_MAIN(Run())
