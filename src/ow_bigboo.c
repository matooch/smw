// Big Boo (ticket 088a, BOSSES.md 11.4): the pure part. The stock room looks at one player, draws random numbers and fades him with
// the palette, so this is a fight of its own, in a ghost house's own hall. His times are the stock ones.
#include "ow_boss.h"
#include <string.h>

enum {
  kIntroFrames = 100, kOverFrames = 240,
  kHidden = 192, kStill = 80, kFadeIn = 48, kOut = 300, kHurt = 40, kFadeOut = 32,
  kTurnWait = 50,             // He looks round this long after you are behind him.
  kHigh = -108, kLow = -30,   // His middle, px over the floor.
  kGravity = 3, kThrow = 46, kThrowUp = -96, kThrowOver = -40, kWall = 24,
};

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int Sine(int a) {  // 256 to the circle, -256..256.
  static const uint16_t quarter[9] = {0, 50, 98, 142, 181, 213, 237, 251, 256};
  int b = a & 127, c = b > 64 ? 128 - b : b, v = c == 64 ? 256 : (quarter[c / 8] * (8 - c % 8) + quarter[c / 8 + 1] * (c % 8)) / 8;
  return a & 128 ? -v : v;
}

static int House(const OwBoss *b) { return Clamp(b->stronghold - kOwHouse, 0, kOwHouses - 1); }

static void Home(OwBoss *b, int i) {  // Two for each player, on both sides.
  int side = 40 + i / 2 * 18;
  b->shot[i] = (OwBossShot){(i & 1 ? side : OwBossWidth(b) - side) * 16, 0, kBlockLies, 0, 0};
  b->spot[i] = 0;
}

void OwBigBooBegin(OwBoss *b, const OwArena *arena, int house) {
  OwBossBegin(b, kOwBossBigBoo, house, arena);
  b->state = kBossIntro;
  b->hp = b->hp_max = kBigBooHits, b->spots = 0;
  b->body[0].x = OwBossWidth(b) / 2 * 16, b->body[0].y = kHigh * 16, b->body[0].dir = 1;
}

int OwBigBooShown(const OwBoss *b) {
  int t = b->timer;
  if (b->state == kBossBeaten) return t < 60 ? kBooSolid : Clamp(kBooSolid - (t - 60) / 4, 0, kBooSolid);
  if (b->state != kBossWalk) return 0;
  return b->step == kBooFadeIn ? t * kBooSolid / kFadeIn : b->step == kBooOut || b->step == kBooHurt ? kBooSolid : b->step == kBooFadeOut ? kBooSolid - t * kBooSolid / kFadeOut : 0;
}

int OwBigBooRing(const OwBoss *b) { return b->state == kBossWalk ? House(b) * 2 : 0; }

void OwBigBooRinger(const OwBoss *b, int i, int *x, int *y) {
  int a = b->bomb_wait + i * 256 / (House(b) ? House(b) * 2 : 1);
  *x = (b->body[0].x + Sine(a + 64) * kBooRing / 16) >> 4, *y = (b->body[0].y + Sine(a) * kBooRing / 16) >> 4;
}

static void Stage(OwBoss *b, int step) { b->step = step, b->timer = 0; }

// Where he comes back: of three places the one that is farthest from whoever is nearest to it.
static void Appear(OwBoss *b) {
  int best = -1;
  for (int i = 0; i < 3; i++) {
    int x = OwBossWidth(b) * (i + 1) / 4, near = 1 << 20;
    for (int p = 0; p < kOwPlayers; p++)
      if (b->players >> p & 1) {
        int d = b->px[p] < x ? x - b->px[p] : b->px[p] - x;
        near = d < near ? d : near;
      }
    if (near > best) best = near, b->body[0].x = x * 16;
  }
  b->target = OwBossNextPlayer(b->players, b->target);
  b->body[0].dir = b->px[b->target] * 16 < b->body[0].x ? -1 : 1;
  b->body[0].vx = 0, b->body[0].y = kHigh * 16, b->attacks++;
}

// He drifts the way he looks, high and low by turns and down on his target when he is near, and looks round for whoever got behind him.
static void Drift(OwBoss *b) {
  OwBossBody *o = &b->body[0];
  int most = 20 + 3 * House(b), t = b->timer, ahead = (b->px[b->target] * 16 - o->x) * o->dir;
  bool behind = ahead < 0;
  b->minion_count = behind ? b->minion_count + 1 : 0;
  if (behind && b->minion_count >= kTurnWait) o->dir = -o->dir, b->minion_count = 0;
  if (t % 4 == 0) o->vx = Clamp(o->vx + o->dir, -most, most);
  o->x = Clamp(o->x + o->vx, 40 * 16, (OwBossWidth(b) - 40) * 16);
  int to = (kHigh + kLow) * 8 - Sine(t * 256 / (220 - 20 * House(b)) + 64) * (kLow - kHigh) / 32;
  if (ahead > -24 * 16 && ahead < 64 * 16) to = kLow * 16;
  o->y += Clamp(to - o->y, -20, 20);
}

static void Break(OwBoss *b, int i) {
  b->shot[i].life = kBlockBack, b->shot[i].hit = 0;
  b->events |= kBossEvThud;
}

static void Blocks(OwBoss *b) {
  int want = 2 * __builtin_popcount(b->players);
  for (int i = 0; i < want && i < kOwBossShots; i++)
    if (!b->shot[i].life) Home(b, i);
  for (int i = 0; i < kOwBossShots; i++) {
    OwBossShot *s = &b->shot[i];
    if (s->life > kBlockFlies) {
      if (--s->life == kBlockFlies) Home(b, i);
      continue;
    }
    if (s->hit && !(b->players >> (s->hit - 1) & 1)) Break(b, i);  // Whoever had it is gone.
    if (s->life != kBlockFlies) continue;
    int vy = Clamp((int8_t)s->pad + kGravity, -127, 64);
    s->pad = (uint8_t)vy, s->x += s->vx, b->spot[i] += vy;
    int x = s->x - b->body[0].x, y = b->spot[i] - 128 - b->body[0].y;
    if (b->state == kBossWalk && b->step == kBooOut && (x / 16) * (x / 16) + (y / 16) * (y / 16) < 34 * 34) {
      Break(b, i);
      b->hp--, b->flash = 16, b->events |= kBossEvGrowl;
      Stage(b, kBooHurt);
      if (!b->hp) b->state = kBossBeaten;
    } else if (s->x < kWall * 16 || s->x > (OwBossWidth(b) - kWall) * 16 || b->spot[i] < -(b->arena.height - 1) * 256) {
      Break(b, i);
    } else if (b->spot[i] >= 0) {
      b->spot[i] = 0, s->pad = 0;
      if (s->vx <= 24 && s->vx >= -24) s->life = kBlockLies, s->vx = 0;  // Thrown forward it slides on, up to the wall.
    }
  }
}

void OwBigBooStep(OwBoss *b, unsigned inside) {
  b->events = 0;
  if (b->timer < 0xffff) b->timer++;
  if (b->flash) b->flash--;
  for (int i = 0; i < kOwPlayers; i++)
    if (b->away[i] < 255) b->away[i]++;
  b->bomb_wait++;
  if (b->state == kBossBeaten) {
    if (b->timer >= kOverFrames) b->kind = kOwBossNone;
    return;
  }
  b->players = inside;
  b->minions = inside ? 0 : b->minions + 1;
  if (b->minions >= kBooEmpty) {  // Nobody is left: the next one starts from the beginning.
    b->kind = kOwBossNone;
    return;
  }
  if (!inside) return;
  if (!(inside >> b->target & 1)) b->target = OwBossNextPlayer(inside, b->target);
  Blocks(b);
  if (b->state == kBossIntro) {
    if (b->timer >= kIntroFrames) b->state = kBossWalk, Stage(b, kBooHidden);
    return;
  }
  if (b->state != kBossWalk) return;
  switch (b->step) {
  case kBooHidden: if (b->timer >= kHidden) Appear(b), Stage(b, kBooStill); break;
  case kBooStill: if (b->timer >= kStill) Stage(b, kBooFadeIn), b->events |= kBossEvScrape; break;
  case kBooFadeIn: if (b->timer >= kFadeIn) Stage(b, kBooOut); break;
  case kBooOut:
    Drift(b);
    if (b->timer >= kOut + (b->spots & inside ? kBooLamp : 0)) Stage(b, kBooFadeOut);  // spots: who wears a ghost lamp.
    break;
  case kBooHurt: if (b->timer >= kHurt) Stage(b, kBooFadeOut); break;
  case kBooFadeOut: if (b->timer >= kFadeOut) Stage(b, kBooHidden); break;
  }
}

int OwBigBooHeld(const OwBoss *b, int player) {
  for (int i = 0; i < kOwBossShots; i++)
    if (b->shot[i].life == kBlockLies && b->shot[i].hit == player + 1) return i;
  return -1;
}

bool OwBigBooTake(OwBoss *b, int player, int x, int feet) {
  if (OwBigBooHeld(b, player) >= 0) return false;
  for (int i = 0; i < kOwBossShots; i++) {
    int dx = b->shot[i].x / 16 - x, dy = b->spot[i] / 16 - feet;
    if (b->shot[i].life != kBlockLies || b->shot[i].hit || dx < -14 || dx > 14 || dy < -20 || dy > 20) continue;
    b->shot[i].hit = player + 1;
    return true;
  }
  return false;
}

void OwBigBooThrow(OwBoss *b, int player, int dir, int run, int way) {
  int i = OwBigBooHeld(b, player);
  if (i < 0) return;
  OwBossShot *s = &b->shot[i];
  s->hit = 0, s->life = kBlockFlies;
  s->vx = way < 0 ? Clamp(run / 2, -24, 24) : way > 0 ? dir * 6 : dir * kThrow;
  s->pad = (uint8_t)(way < 0 ? kThrowUp : way > 0 ? 0 : kThrowOver);
}
