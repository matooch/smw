// Ticket 089c: Reznor's wheel, his fire and his bridge (BOSSES.md 11.5).
#include <stdlib.h>
#include "../src/ow_boss.h"
#include "test.h"

static OwBoss b;

static void Step(int frames, unsigned inside) {
  while (frames--) OwReznorStep(&b, inside);
}

static void Fresh(unsigned inside) {
  static const OwArena arena = {1000, 1017, 1016, 1016, 1016, 1016, 1016, 100, 12};
  OwReznorBegin(&b, &arena, 144, -96);
  for (int p = 0; p < 4; p++) b.px[p] = 60, b.py[p] = 0;
  for (int i = 0; i < 300 && b.state != kBossWalk; i++) {
    CHECK(!OwReznorHit(&b, 0));  // Not while they talk.
    Step(1, inside);
  }
}

static void Wheel(void) {
  Fresh(1);
  int x, y, x0, y0, low[4] = {0};
  OwReznorPlatform(&b, 1, 0, &x0, &y0);
  for (int t = 0; t < kReznorTurn; t++) {
    int px, py;
    Step(1, 1);
    for (int i = 0; i < 4; i++) {
      OwReznorPlatform(&b, i, 0, &x, &y);
      OwReznorPlatform(&b, i, 1, &px, &py);
      int r = (x - 144) * (x - 144) + (y + 96) * (y + 96);
      CHECK(abs(x - px) <= 2 && abs(y - py) <= 2 && r > 46 * 46 && r < 50 * 50);
      low[i] |= y == -48;  // Everyone comes down to where a jump reaches, and over the head of whoever stands.
      CHECK(y + kReznorDeep <= -32);
    }
  }
  OwReznorPlatform(&b, 1, 0, &x, &y);
  CHECK(x == x0 && y == y0 && low[0] && low[1] && low[2] && low[3]);
}

static void FireAt(void) {
  Fresh(3);
  b.px[1] = 250;
  int last[4] = {0}, shots = 0, lifted = 0;
  for (int t = 1; t < 2000; t++) {
    lifted = b.spot[2] <= kReznorLift ? lifted + 1 : 0;
    Step(1, 3);
    for (int i = 0; i < 4; i++)
      if (b.shot[i].life == 1) {
        int x, y, x1, y1;
        CHECK(!last[i] || t - last[i] >= 256);
        if (i == 2 && last[i]) CHECK(lifted == kReznorLift);
        last[i] = t, shots++;
        OwReznorPlatform(&b, i, 0, &x, &y);
        int p = abs(x - 60) < abs(x - 250) ? 0 : 1;  // Both stand on the bridge: the nearer one is the one it flies to.
        if (abs(x - 155) < 6) continue;
        OwBoss later = b;
        int best = 999;
        for (int age = 1; age < 255; age++) {
          later.shot[i].life = age, OwReznorBall(&later, i, &x1, &y1);
          int d = abs(x1 - b.px[p]) + abs(y1 + 12);
          best = d < best ? d : best;
        }
        CHECK(best < 24);
      }
  }
  CHECK(shots > 20);
}

static int Bridge(unsigned inside) {
  Fresh(inside);
  CHECK(OwReznorHit(&b, 0) && !OwReznorHit(&b, 0) && b.hp == 3);  // One hit each.
  Step(400, inside);
  CHECK(!b.step);
  CHECK(OwReznorHit(&b, 1));
  int t = 0;
  while (b.step < kReznorPairs && t < 3000) Step(1, inside), t++;
  CHECK(b.kind && b.hp == 2);
  return t;
}

static void Ends(void) {
  int two = Bridge(3), four = Bridge(15);
  CHECK(two >= 6 * 64 && two <= 6 * 66 && four >= 12 * 64 && four <= 12 * 65);
  Step(kReznorEmpty - 10, 0), Step(1, 8);  // One comes back in time: nothing is lost.
  CHECK(b.kind && b.hp == 2 && b.step == kReznorPairs);
  Step(kReznorEmpty, 0);
  CHECK(!b.kind);
  Bridge(1);
  CHECK(OwReznorHit(&b, 2) && b.state == kBossWalk && OwReznorHit(&b, 3));
  CHECK(!b.hp && b.state == kBossBeaten && !b.step);  // Four in all, however many players, and the bridge is back.
  Step(200, 0);
  CHECK(b.kind);  // The end is for everyone, also without anyone.
  Step(100, 1);
  CHECK(!b.kind);
}

TEST_MAIN(Wheel(); FireAt(); Ends())
