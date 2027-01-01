#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "ow_tally.h"

static OwTally t;
static OwInv v;
static uint32_t clk, coins;
static void Step(int frames, bool muted, bool hidden) {
  while (frames--) OwTallyUpdate(&t, ++clk, &v, coins, muted, hidden);
}

int main(void) {
  v.item[0] = 1, v.count[0] = 5;
  Step(1, false, false);
  assert(!t.lines);  // What was there at the start is no find.
  v.count[0] = 6, Step(1, false, false);
  v.count[0] = 8, Step(60, false, false);
  assert(t.lines == 1 && t.line[0].item == 1 && t.line[0].n == 3);
  Step(kTallyShow - 60, false, false);  // One short of 3 seconds after the last of it.
  assert(t.lines == 1);
  Step(1, false, false);
  assert(!t.lines);  // Times out, and starts from nothing again.
  v.count[0] = 9, Step(1, false, false);
  assert(t.line[0].n == 1);
  // A rollback takes it back and returns it: counted once. Twice over, too.
  for (int i = 0; i < 2; i++) {
    v.count[0] = 8, Step(3, false, false);
    v.count[0] = 9, Step(3, false, false);
  }
  assert(t.line[0].n == 1);
  Step(kTallyRollback, false, false);  // Long after: used one, dug one.
  v.count[0] = 8, Step(20, false, false);
  v.count[0] = 9, Step(1, false, false);
  assert(t.line[0].n == 2);
  // Moving, splitting, holding, wearing: the totals do not change.
  Step(kTallyShow, false, false);
  v.item[9] = 1, v.count[9] = 4, v.count[0] = 5, Step(1, false, false);
  v.hitem = 1, v.hcount = 4, v.item[9] = v.count[9] = 0, Step(1, false, false);
  v.item[1] = kOwItemCape, v.count[1] = 1, Step(1, false, false);
  assert(t.lines == 1 && t.line[0].item == kOwItemCape);
  Step(kTallyShow, false, false);
  v.equip = kOwItemCape, v.item[1] = v.count[1] = 0, Step(1, false, false);
  v.acc[0] = 0, Step(1, false, false);
  assert(!t.lines);
  // Five kinds at once: the four that fit, coins among them.
  coins = 7;
  for (int i = 2; i < 6; i++) v.item[i] = 8 + i, v.count[i] = i;
  Step(1, false, false);
  assert(t.lines == kTallyLines && t.line[kTallyLines - 1].n == 5);
  // Hidden lines wait; a trade is no find, nor is what lands as the screen closes.
  Step(100, false, false);
  Step(kTallyShow, false, true);
  assert(t.lines == kTallyLines);
  Step(kTallyShow, false, false);
  coins = 100, Step(1, true, true);
  coins = 200, Step(1, false, false);
  assert(!t.lines);
  // Another world or a join: the clock jumps.
  clk += 5000, coins = 900, Step(1, false, false);
  assert(!t.lines);
  puts("ow_tally_test ok");
  return 0;
}
