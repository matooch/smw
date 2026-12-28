// Ticket 088a: Big Boo's rounds, his blocks and his ring (BOSSES.md 11.4).
#include <stdlib.h>
#include <string.h>
#include "../src/ow_boss.h"
#include "test.h"

static OwBoss b;

static void Fresh(unsigned inside, int house) {
  static const OwArena arena = {1000, 1017, 1018, 1018, 1018, 1018, 1018, 100, 10};
  OwBigBooBegin(&b, &arena, kOwHouse + house);
  for (int p = 0; p < 4; p++) b.px[p] = 260, b.py[p] = 0;
  for (int i = 0; i < 300 && b.state != kBossWalk; i++) OwBigBooStep(&b, inside);
  CHECK(b.state == kBossWalk && b.step == kBooHidden && b.hp == 3);
}

static int Stage(int stage, unsigned inside) {  // Frames until he is there.
  int n = 0;
  for (; b.step != stage && n < 2000; n++) OwBigBooStep(&b, inside);
  return n;
}

static void Rounds(void) {
  for (int house = 0; house < kOwHouses; house++)
    for (int lamp = 0; lamp < 2; lamp++) {
      Fresh(1, house);
      b.spots = lamp;
      CHECK(Stage(kBooStill, 1) == 192 && !OwBigBooShown(&b));
      CHECK(b.body[0].x < 260 * 16 - 60 * 16);  // Away from the player.
      CHECK(Stage(kBooFadeIn, 1) == 80 && Stage(kBooOut, 1) == 48);
      int low = -999, high = 999, turns = 0, dir = b.body[0].dir, frames = 0, x, y;
      for (; b.step == kBooOut; frames++) {
        CHECK(OwBigBooShown(&b) == kBooSolid && OwBigBooRing(&b) == house * 2);
        for (int i = 0; i < OwBigBooRing(&b); i++) {
          OwBigBooRinger(&b, i, &x, &y);
          x -= b.body[0].x >> 4, y -= b.body[0].y >> 4;
          CHECK(x * x + y * y > 43 * 43 && x * x + y * y < 49 * 49);
        }
        low = b.body[0].y / 16 > low ? b.body[0].y / 16 : low, high = b.body[0].y / 16 < high ? b.body[0].y / 16 : high;
        turns += dir != b.body[0].dir, dir = b.body[0].dir;
        CHECK(b.body[0].x >= 40 * 16 && b.body[0].x <= (OwBossWidth(&b) - 40) * 16);
        b.px[0] = frames < 120 ? 20 : 270;
        OwBigBooStep(&b, 1);
      }
      CHECK(frames == 300 + 120 * lamp && low >= -48 && high <= -98 && turns);
      CHECK(Stage(kBooHidden, 1) == 32);
    }
}

// Three hits, whatever the number of players. He is hit only while he is out.
static void Hits(void) {
  for (int n = 1; n <= 4; n++) {
    unsigned inside = (1 << n) - 1;
    Fresh(inside, 2);
    int blocks = 0;
    for (int i = 0; i < kOwBossShots; i++) blocks += b.shot[i].life == kBlockLies;
    CHECK(blocks == 2 * n);
    for (int hits = 0; hits < 3; hits++) {
      for (int out = 0; out < 2; out++) {
        if (out) Stage(kBooOut, inside);
        else Stage(kBooStill, inside);
        for (int i = 0; i < 100 && b.shot[0].life != kBlockLies; i++) OwBigBooStep(&b, inside);
        if (out) Stage(kBooOut, inside);
        CHECK(OwBigBooTake(&b, n - 1, b.shot[0].x / 16, 0) && OwBigBooHeld(&b, n - 1) == 0 && !OwBigBooTake(&b, n - 1, b.shot[1].x / 16, 0));
        b.shot[0].x = b.body[0].x, b.spot[0] = -7 * 16;
        OwBigBooThrow(&b, n - 1, 1, 0, -1);
        for (int i = 0; i < 70; i++) OwBigBooStep(&b, inside);
        CHECK(b.hp == 3 - hits - out);
        if (!out) CHECK(b.shot[0].life == kBlockLies && !b.spot[0]);  // It went through him and lies on the floor.
      }
      CHECK((b.hp == 0) == (b.state == kBossBeaten));
    }
    for (int i = 0; i < 300 && b.kind; i++) OwBigBooStep(&b, 0);  // Beaten, he goes even when nobody looks.
    CHECK(!b.kind);
  }
}

// Players who grab and throw at random: there is always a block for whoever has none.
static void Never(void) {
  srand(5);
  for (int n = 1; n <= 4; n++) {
    Fresh((1 << n) - 1, 0);
    int without[4] = {0};
    for (int t = 0; t < 40000; t++) {
      unsigned inside = 0;
      for (int p = 0; p < n; p++) inside |= (t / 700 + p) % 5 ? 1 << p : 0;
      if (!inside) inside = 1;
      b.hp = 3;
      OwBigBooStep(&b, inside);
      for (int p = 0; p < 4; p++) {
        int held = OwBigBooHeld(&b, p);
        if (!(inside >> p & 1)) {
          CHECK(held < 0);
          continue;
        }
        if (held >= 0) {
          b.shot[held].x = (24 + rand() % (OwBossWidth(&b) - 48)) * 16, b.spot[held] = -(rand() % 90) * 16;
          if (rand() % 40 == 0) OwBigBooThrow(&b, p, rand() % 2 ? 1 : -1, rand() % 97 - 48, rand() % 3 - 1);
          continue;
        }
        int free = 0;
        for (int i = 0; i < kOwBossShots; i++) {
          if (b.shot[i].life != kBlockLies || b.shot[i].hit) continue;
          free++;
          CHECK(!b.spot[i] && b.shot[i].x >= 24 * 16 && b.shot[i].x <= (OwBossWidth(&b) - 24) * 16);  // Where a player can stand.
        }
        without[p] = free ? 0 : without[p] + 1;
        CHECK(without[p] < 200);
        if (free && rand() % 60 == 0)
          for (int i = 0; i < kOwBossShots; i++)
            if (OwBigBooTake(&b, p, b.shot[i].x / 16, 0)) break;
      }
    }
  }
}

static void Empty(void) {
  Fresh(1, 1);
  b.hp = 1;
  for (int i = 0; i < kBooEmpty - 1; i++) OwBigBooStep(&b, 0);
  CHECK(b.kind == kOwBossBigBoo);
  OwBigBooStep(&b, 1);
  for (int i = 0; i < kBooEmpty; i++) OwBigBooStep(&b, 0);
  CHECK(!b.kind);  // Nobody there: over, and the next one starts afresh.
}

TEST_MAIN(Rounds(); Hits(); Never(); Empty();)
