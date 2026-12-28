// Reznor (ticket 089c, BOSSES.md 11.5): the pure part. The stock room looks at one player, draws random numbers and turns the
// whole screen in mode 7, so this is a fight of its own, in the castle's own room. Its numbers are the stock ones.
#include "ow_boss.h"
#include <string.h>

enum { kWheel = 4, kIntroFrames = 100, kOverFrames = 240 };

static int Sine(int a) {  // kReznorTurn to the circle, -256..256.
  static const uint16_t quarter[17] = {0, 25, 50, 74, 98, 121, 142, 162, 181, 198, 213, 226, 237, 245, 251, 255, 256};
  int b = a & 255, c = b > 128 ? 256 - b : b, v = c == 128 ? 256 : (quarter[c / 8] * (8 - c % 8) + quarter[c / 8 + 1] * (c % 8)) / 8;
  return a & 256 ? -v : v;
}

static int Root(int n) {
  int r = 0;
  while ((r + 1) * (r + 1) <= n) r++;
  return r;
}

void OwReznorBegin(OwBoss *b, const OwArena *arena, int hub_x, int hub_y) {
  OwBossBegin(b, kOwBossReznor, 0, arena);
  b->state = kBossIntro;
  b->hp = b->hp_max = kReznors, b->spots = (1 << kReznors) - 1;
  b->body[0].x = hub_x * 16, b->body[0].y = hub_y * 16;
  for (int i = 0; i < kReznors; i++) b->spot[i] = kReznorLift + 20 + i * kReznorEvery / kReznors;
}

void OwReznorPlatform(const OwBoss *b, int i, int back, int *x, int *y) {
  int a = b->spot[kWheel] - back + i * kReznorTurn / kReznors, sink = b->state == kBossBeaten ? b->timer - back - kReznorHolds : 0;
  *x = (b->body[0].x >> 4) + ((Sine(a + kReznorTurn / 4) * kReznorRadius + 128) >> 8);
  *y = (b->body[0].y >> 4) + ((Sine(a) * kReznorRadius + 128) >> 8) - (sink > 0 ? sink * sink / 32 : 0);
}

bool OwReznorBall(const OwBoss *b, int i, int *x, int *y) {
  const OwBossShot *s = &b->shot[i], *v = &b->shot[i + kReznors];
  *x = s->x + s->vx * s->life / 16, *y = v->x + v->vx * s->life / 16;
  return s->life;
}

static void Fire(OwBoss *b, int i) {
  int x, y, dx = 0, dy = 0, best = 1 << 30;
  OwReznorPlatform(b, i, 0, &x, &y);
  y -= kReznorHigh - 8;
  for (int p = 0; p < kOwPlayers; p++) {
    int px = b->px[p] - x, py = b->py[p] - 12 - y;
    if (b->players >> p & 1 && px * px + py * py < best) best = px * px + py * py, dx = px, dy = py;
  }
  int len = Root(dx * dx + dy * dy);
  if (!len) dy = len = 1;
  b->shot[i] = (OwBossShot){x, dx * 16 / len, 1, 0, 0};
  b->shot[i + kReznors] = (OwBossShot){y, dy * 16 / len, 0, 0, 0};
  b->events |= kBossEvGrowl;
}

void OwReznorStep(OwBoss *b, unsigned inside) {
  b->events = 0;
  if (b->timer < 0xffff) b->timer++;
  if (b->flash) b->flash--;
  for (int i = 0; i < kOwPlayers; i++) {
    if (b->away[i] < 255) b->away[i]++;
    if (b->open_hits[i] && b->open_hits[i] < 255) b->open_hits[i]++;
  }
  b->spot[kWheel] = (b->spot[kWheel] + 1) % kReznorTurn;
  if (b->state == kBossBeaten) {
    if (b->timer >= kOverFrames) b->kind = kOwBossNone;
    return;
  }
  b->players = inside;
  b->minions = inside ? 0 : b->minions + 1;
  if (b->minions >= kReznorEmpty) {  // Nobody is left: the next one meets all four, and a whole bridge.
    b->kind = kOwBossNone;
    return;
  }
  if (b->state == kBossIntro) {
    if (b->timer >= kIntroFrames) b->state = kBossWalk, b->timer = 0;
    return;
  }
  if (b->timer == 60) b->attacks = 1;  // They have had their say.
  for (int i = 0; i < kReznors; i++) {
    int x, y;
    if (b->shot[i].life) b->shot[i].life++;
    if (OwReznorBall(b, i, &x, &y) && (x < 16 || x > OwBossWidth(b) - 16 || y < -b->arena.height * 16 || y > 24 || b->shot[i].life == 255)) b->shot[i].life = 0;
    if (!(b->spots >> i & 1) || --b->spot[i] > 0) continue;
    if (inside) Fire(b, i);
    b->spot[i] = kReznorEvery;
  }
  if (b->hp > kReznors / 2 || b->step == kReznorPairs) return;
  if (!b->bomb_wait) {
    b->bomb_wait = __builtin_popcount(inside) > 2 ? 2 * kReznorPair : kReznorPair;
  } else if (!--b->bomb_wait) {
    b->step++;
    b->events |= kBossEvThud;
  }
}

bool OwReznorHit(OwBoss *b, int i) {
  if (b->state != kBossWalk || !(b->spots >> i & 1)) return false;
  b->spots &= ~(1 << i);
  b->open_hits[i] = 1, b->flash = 16;
  if (--b->hp) return true;
  memset(b->shot, 0, sizeof(b->shot));
  b->state = kBossBeaten, b->timer = b->step = b->bomb_wait = 0;  // The bridge comes back for good.
  return true;
}
