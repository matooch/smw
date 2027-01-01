// The fights of the side strongholds after the lookout (ticket 279): the pure part. See ow_side.h.
#include "ow_side.h"
#include <stdlib.h>
#include <string.h>

static int Clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

static void Enter(OwBoss *b, int state) {
  b->state = state, b->timer = 0;
  memset(b->open_hits, 0, sizeof(b->open_hits));
  for (int p = 0; p < kOwPlayers && kOwBossDefs[b->kind].states[state].flags & kBossOpen; p++)
    b->hit_wait[p] = Clamp(b->hit_wait[p], 0, kBossHitWait);
}

// Everyone alive has landed their two hits.
static bool Enough(const OwBoss *b) {
  for (int p = 0; p < kOwPlayers; p++)
    if (b->players >> p & 1 && b->open_hits[p] < 2) return false;
  return true;
}

static int Nearest(const OwBoss *b, int x) {
  int best = -1, d = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    int q = b->px[p] < x ? x - b->px[p] : b->px[p] - x;
    if (b->players >> p & 1 && (best < 0 || q < d)) best = p, d = q;
  }
  return best;
}

// Over and gone once he is beaten, or once nobody has been there for a while. True: nothing else to do.
static bool Idle(OwBoss *b) {
  if (b->state == kBossBeaten) {
    if (++b->timer >= kOwBossDefs[b->kind].states[kBossBeaten].frames[0]) b->kind = kOwBossNone;
    return true;
  }
  if (!b->players) {
    if (++b->minions >= kBooEmpty) b->kind = kOwBossNone;
    return true;
  }
  b->minions = 0;
  return false;
}

// ---- The cloud guy.

const OwBossState kCloudGuyStates[kBossStates] = {
  [kBossWalk] = {"pass", {0}, 0},
  [kBossCrouch] = {"puff", {45}, 0},
  [kBossCharge] = {"gust", {90}, 0},
  [kBossTremble] = {"mark", {60}, 0},
  [kBossLand] = {"lightning", {20}, 0},
  [kBossLeap] = {"swoop", {40}, 0},
  [kBossDizzy] = {"laugh", {90}, kBossOpen},
  [kBossCall] = {"rise", {40}, 0},
  [kBossBeaten] = {"beaten", {90}, kBossSafe},
};

const OwNestCloud kNestCloud[kNestClouds] = {{48, -48}, {176, -48}, {304, -48}, {112, -96}, {240, -96}};

enum {
  kHigh = -100, kLow = -8, kEdge = 40, kPassSpeed = 32,
  kFirstEgg = 30, kNextEgg = 50, kEggFast = 4, kSpinyLife = 240,  // Life goes down every fourth frame.
  kBoltWide = 34, kBoltHigh = 52,
};

void OwCloudGuyBegin(OwBoss *b) { b->body[0] = (OwBossBody){.x = kEdge * 16, .y = kHigh * 16, .dir = 1, .alive = 1}; }

static int EggTime(const OwBoss *b, int i) { return kFirstEgg + i * kNextEgg + b->attacks * 7 % 20; }

int OwCloudGuyEgg(const OwBoss *b) {
  for (int i = 0; i < kGuyEggs && b->state == kBossWalk; i++) {
    int left = EggTime(b, i) - b->timer;
    if (left > 0 && left <= kGuyEggShown) return left;
  }
  return 0;
}

int OwCloudGuyGust(const OwBoss *b) { return b->state == kBossCharge ? b->body[0].dir : 0; }

bool OwCloudGuyBolt(const OwBoss *b, int x, int feet) {
  return b->state == kBossLand && abs(x - b->body[1].x) <= kBoltWide && feet <= b->body[1].y + 2 && feet > b->body[1].y - kBoltHigh;
}

static void DropEgg(OwBoss *b) {
  for (int i = 0; i < kOwBossShots; i++)
    if (!b->shot[i].life) {
      b->shot[i] = (OwBossShot){.x = b->body[0].x >> 4, .life = kSpinyLife};
      b->spot[i] = (b->body[0].y >> 4) - 8;
      b->events |= kBossEvScrape;
      return;
    }
}

static void StepSpinies(OwBoss *b) {
  for (int i = 0; i < kOwBossShots; i++) {
    OwBossShot *s = &b->shot[i];
    if (!s->life) continue;
    if (!(b->timer & 3)) s->life--;
    if (!s->hit) {
      int from = b->spot[i], to = from + 1 + s->pad / 8;
      if (s->pad < 8 * (kEggFast - 1)) s->pad++;
      b->spot[i] = to < 0 ? to : 0;
      if (to >= 0) s->hit = 1 + kNestClouds;
      for (int c = 0; c < kNestClouds; c++)
        if (from <= kNestCloud[c].y && to >= kNestCloud[c].y && s->x >= kNestCloud[c].x - 4 && s->x < kNestCloud[c].x + kNestCloudWide + 4)
          s->hit = 1 + c, b->spot[i] = kNestCloud[c].y;
      int p = Nearest(b, s->x);
      if (s->hit) s->vx = p >= 0 && b->px[p] < s->x ? -1 : 1;
    } else if (b->timer & 1) {
      int lo = s->hit > kNestClouds ? 24 : kNestCloud[s->hit - 1].x + 6, hi = s->hit > kNestClouds ? OwBossWidth(b) - 24 : lo + kNestCloudWide - 12;
      s->x += s->vx;
      if (s->x <= lo) s->x = lo, s->vx = 1;
      if (s->x >= hi) s->x = hi, s->vx = -1;
    }
  }
}

// The cloud the target stands on or is over, or the floor around them.
static void Mark(OwBoss *b) {
  b->target = OwBossNextPlayer(b->players, b->target);
  int x = b->px[b->target], y = b->py[b->target];
  b->body[1].x = Clamp(x, 48, OwBossWidth(b) - 48), b->body[1].y = 0, b->spots = 0;
  for (int c = kNestClouds - 1, top = 1; c >= 0; c--)
    if (x >= kNestCloud[c].x - 8 && x < kNestCloud[c].x + kNestCloudWide + 8 && y <= kNestCloud[c].y + 8 && (top > 0 || kNestCloud[c].y < top))
      b->body[1].x = kNestCloud[c].x + kNestCloudWide / 2, b->body[1].y = top = kNestCloud[c].y;
}

// On his way to (x, y) px; there on the state's last frame.
static void Glide(OwBoss *b, int x, int y) {
  int left = kCloudGuyStates[b->state].frames[0] - b->timer + 1;
  b->body[0].x += (x * 16 - b->body[0].x) / left, b->body[0].y += (y * 16 - b->body[0].y) / left;
}

void OwCloudGuyStep(OwBoss *b) {
  if (Idle(b)) return;
  OwBossBody *o = &b->body[0];
  bool done = ++b->timer >= kCloudGuyStates[b->state].frames[0], right = b->attacks / 3 & 1;
  StepSpinies(b);
  switch (b->state) {
  case kBossWalk: {
    int far = OwBossWidth(b) - kEdge;
    o->x += o->dir * kPassSpeed;
    for (int i = 0; i < kGuyEggs; i++)
      if (b->timer == EggTime(b, i)) DropEgg(b);
    if (o->dir > 0 ? o->x < far * 16 : o->x > kEdge * 16) break;
    o->x = (o->dir > 0 ? far : kEdge) * 16, o->dir = -o->dir;
    b->attacks++, b->step++;
    if (b->step == 3) Enter(b, kBossLeap), b->events |= kBossEvGrowl;
    else if (b->step == 1) Enter(b, kBossCrouch);
    else if (2 * b->hp < b->hp_max) Mark(b), Enter(b, kBossTremble);
    else Enter(b, kBossWalk);
    break;
  }
  case kBossCrouch:
    if (done) Enter(b, kBossCharge), b->events |= kBossEvScrape;
    break;
  case kBossTremble:
    if (done) Enter(b, kBossLand), b->events |= kBossEvThud;
    break;
  case kBossLeap:  // Into the gap between two of the lower clouds.
    Glide(b, right ? 272 : 144, kLow);
    if (done) Enter(b, kBossDizzy);
    break;
  case kBossDizzy:
    if (done || Enough(b)) Enter(b, kBossCall);
    break;
  case kBossCall:
    Glide(b, right ? OwBossWidth(b) - kEdge : kEdge, kHigh);
    if (done) b->step = 0, o->dir = right ? -1 : 1, Enter(b, kBossWalk);
    break;
  default:
    if (done) Enter(b, kBossWalk);
  }
}
