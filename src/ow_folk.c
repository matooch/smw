#include "ow_folk.h"
#include <stddef.h>
#include <string.h>
#include "ow_inv.h"
#include "ow_items.h"
#include "ow_rng.h"

bool OwHasTrait(const OwPersona *p, int trait) { return p->trait[0] == trait || p->trait[1] == trait; }

OwPersona OwPersonaOf(uint64_t seed, int32_t left, int home, int count, int gen) {
  // First traits are dealt from one shuffled deck per village, so neighbours differ and so do the next to move in.
  uint8_t deck[kTraits] = {0};
  OwRng rng;
  OwRngSeed(&rng, seed + 160 + ((uint64_t)(uint32_t)left << 32) + (gen >> 1));
  for (int i = 0; i < kTraits; i++) {
    int j = OwRngRange(&rng, i + 1);
    deck[i] = deck[j];
    deck[j] = i;
  }
  uint32_t h = OwHash3(seed + 160, left, home + 8 * gen);
  OwPersona p = {.trait = {deck[(home + 5 * (gen & 1)) % kTraits]}};
  bool guard = OwHash3(seed + 161, left, 0) % (count < 3 ? 3 : count) == (uint32_t)home;
  if (guard && p.trait[0] == kTraitTimid) p.trait[0] = kTraitBrave;
  int second = h % kTraits;
  while (second == p.trait[0] || (second < kTraitPaired && (second ^ 1) == p.trait[0]) || (guard && second == kTraitTimid))
    second = (second + 1) % kTraits;
  p.trait[1] = second;
  // Things a player can find or make in the first days.
  static const uint8_t gifts[] = {kOwItemTorch, kMatCoal, kMatCopper, kMatIron, kOwItemMushroom, kOwItemFlower, kOwItemGlass,
                                  kMatClay, kMatSnow, kMatCap, kMatStalk, kMatSand};
  enum { kGifts = sizeof(gifts) };
  int like = (h >> 8) % kGifts;
  p.likes = gifts[like];
  p.dislikes = gifts[(like + 1 + (h >> 13) % (kGifts - 1)) % kGifts];
  p.skill = 1 + (h >> 18) % 5;
  p.fights = guard || OwHasTrait(&p, kTraitBrave);
  if (p.fights && p.skill < 3) p.skill = 3;
  if (OwHasTrait(&p, kTraitTimid)) p.skill = 1;
  p.place = (int)((h >> 21) % 11) * 16 - 80;
  return p;
}

OwFolk *OwFolkFind(const OwFolks *f, int32_t left, int home) {
  for (int i = 0; i < kFolkMax; i++)
    if (f->rec[i].used && f->rec[i].left == left && f->rec[i].home == home)
      return (OwFolk *)&f->rec[i];
  return NULL;
}

static int Sum(const OwFolk *a) {  // Trust that was earned by a quest outweighs any liking.
  int sum = 0;
  for (int p = 0; p < kOwPlayers; p++) sum += a->points[p] + 1000 * a->tier[p];
  return sum;
}

static bool Kept(const OwFolk *a) { return a->died || a->gen || a->grudge; }

OwFolk *OwFolkGet(OwFolks *f, int32_t left, int home) {
  OwFolk *a = OwFolkFind(f, left, home);
  if (a) return a;
  for (int i = 0; i < kFolkMax; i++) {
    OwFolk *b = &f->rec[i];
    if (!b->used) {
      a = b;
      break;
    }
    if (!Kept(b) && (!a || Sum(b) < Sum(a) || (Sum(b) == Sum(a) && b->day < a->day)))
      a = b;
  }
  if (a) *a = (OwFolk){.left = left, .home = home, .used = 1};
  return a;
}

void OwFolkSettle(OwFolk *a, uint32_t clock) {
  if (a->died && clock / kOwDayFrames - (a->died - 1) / kOwDayFrames >= kFolkMourning)
    *a = (OwFolk){.left = a->left, .home = a->home, .used = 1, .gen = a->gen + 1, .away = a->away};
}

enum { kHealFrames = 600 };

static int Missing(const OwFolk *a, uint32_t clock) {
  uint32_t healed = (clock - a->hurt) / kHealFrames;
  return healed < a->wound ? a->wound - (int)healed : 0;
}

int OwFolkHp(const OwFolk *a, const OwPersona *p, uint32_t clock) {
  int hp = OwFolkMaxHp(p) - (a ? Missing(a, clock) : 0);
  return hp > 0 ? hp : 0;
}

int OwFolkFriend(uint64_t seed, int32_t left, int home, int count) {
  return count < 2 ? -1 : (home + 1 + (int)(OwHash3(seed + 162, left, home) % (count - 1))) % count;
}

int OwLevelOf(int points) {
  return points >= 90 ? kLevelBest : points >= 70 ? kLevelClose : points >= 45 ? kLevelFriend : points >= 20 ? kLevelAcquaintance : kLevelStranger;
}

int OwLevelDiscount(int level) {
  static const uint8_t off[kLevels] = {0, 5, 10, 15, 15};
  return off[level];
}

int OwFolkPoints(const OwFolks *f, int32_t left, int home, int player) {
  const OwFolk *a = OwFolkFind(f, left, home);
  return a ? a->points[player] : 0;
}

const OwFolk *OwFolkBest(const OwFolks *f, unsigned players, int *level) {
  const OwFolk *best = NULL;
  int most = 0;
  for (int i = 0; i < kFolkMax; i++)
    for (int p = 0; p < kOwPlayers; p++)
      if (f->rec[i].used && !f->rec[i].died && (players >> p & 1) && f->rec[i].points[p] > most && !OwHostile(f, p, f->rec[i].left))
        best = &f->rec[i], most = best->points[p];
  *level = OwLevelOf(most);
  return *level >= kLevelFriend ? best : NULL;
}

void OwFolkEmote(OwFolk *a, int emote) {
  a->emote = emote;
  a->emote_left = 90;
}

void OwFolkWarm(OwFolk *a, int player, int points) {
  int top = a->grudge >> player & 1 ? 44 : 100, was = a->points[player], now = was + points;
  a->points[player] = now < 0 ? 0 : now > top ? top : now;
  if (OwLevelOf(a->points[player]) > OwLevelOf(was)) OwFolkEmote(a, kEmoteHeart);
}

bool OwFolkFirst(OwFolk *a, int player, uint8_t did, uint32_t clock) {
  uint32_t day = clock / kOwDayFrames + 1;
  if (a->day != day) {
    a->day = day;
    for (int p = 0; p < kOwPlayers; p++) a->did[p] &= 0xf0;
  }
  bool first = !(a->did[player] & did);
  a->did[player] |= did;
  return first;
}

void OwFolkThankDefender(OwFolk *a, int player) {
  if (a && !a->died) OwFolkWarm(a, player, 10);
}

bool OwFolkJoins(const OwPersona *p, int level, int hp, bool fleeing) {
  if (hp * 2 <= OwFolkMaxHp(p) || (fleeing && hp < OwFolkMaxHp(p))) return false;
  return !OwHasTrait(p, kTraitTimid) && (p->fights || level >= kLevelClose);
}

void OwFolkAlarm(OwFolk *a, int foe, int goal, int near) {
  if (a->foe && near >= a->near) return;
  a->foe = foe;
  a->goal = goal;
  a->near = near;
}

static void Walk(OwFolk *a, int to, int speed) {
  int d = to - a->x;
  if (!d) return;
  a->facing_left = d < 0;
  a->moved = 1;
  a->x += d < -speed ? -speed : d > speed ? speed : d;
}

void OwFolkMove(OwFolk *a, const OwPersona *p, int plan_x, bool inside, int door, int min, int max, uint32_t clock) {
  if (a->stepped == clock) return;  // Another zone has the village too and went first.
  if (a->stepped && clock - a->stepped > 1) {  // Nobody was near: the alarm is long over.
    a->mode = kFolkCalm;
    a->swing = a->cool = a->emote_left = a->foe = a->heat = 0;
  }
  a->stepped = clock;
  if (a->died) return;
  if (a->emote_left && !--a->emote_left) a->emote = kEmoteNone;
  a->moved = 0;
  if (a->swing) a->swing--;
  if (a->cool) a->cool--;
  bool low = OwFolkHp(a, p, clock) * 3 <= OwFolkMaxHp(p);
  int was = a->mode;
  if (a->mode == kFolkCalm) {
    a->x = plan_x;
    if (inside) a->x = door;
  }
  if (a->foe) {
    bool fight = p->fights || a->foe == kFoeFollow || a->foe == kFoeCover;
    if (low || a->foe == kFoeShelter || OwHasTrait(p, kTraitTimid)) a->mode = kFolkFlee;
    else if (fight) a->mode = kFolkFight;
    else a->mode = a->foe == kFoeEnemy ? kFolkDodge : kFolkFlee;
    a->heat = a->mode == kFolkFlee ? 300 : 90;
  } else if (a->heat && !--a->heat) {
    a->mode = kFolkReturn;
  }
  if ((was == kFolkCalm || was == kFolkReturn) && a->mode != was && a->mode != kFolkCalm && a->mode != kFolkReturn && !(inside && a->mode == kFolkFlee))
    OwFolkEmote(a, a->mode == kFolkFight ? kEmoteAnger : kEmoteFear);
  int jog = 1 + (clock & 1);
  if (a->wound && clock - a->hurt < 16) {
    a->swing = 0;  // Reeling.
  } else if (a->mode == kFolkFlee) {
    Walk(a, door, OwHasTrait(p, kTraitLazy) ? jog : 2);
  } else if (a->mode == kFolkDodge) {
    int to = a->x + (a->goal > a->x ? -32 : 32);
    if (a->foe) Walk(a, to < min ? min : to > max ? max : to, jog);
  } else if (a->mode == kFolkFight && a->foe && a->foe != kFoeBell) {
    if (a->near > kFolkReach || a->foe == kFoeFollow) {
      if (!a->swing) Walk(a, a->goal < min ? min : a->goal > max ? max : a->goal, jog);
    } else if (!a->cool) {
      a->facing_left = a->goal < a->x;
      a->swing = kFolkSwing;
      a->cool = 120 - 12 * p->skill;
    }
  } else if (a->mode == kFolkReturn) {
    int to = inside ? door : plan_x;
    Walk(a, to, 1);
    if (a->x - to <= 1 && to - a->x <= 1) a->mode = kFolkCalm;
  }
  a->foe = kFoeNone;
  // Nothing worth remembering: give the record back.
  if (a->mode == kFolkCalm && !Kept(a) && !Sum(a) && !Missing(a, clock) && !a->emote_left && a->day != clock / kOwDayFrames + 1)
    *a = (OwFolk){0};
}

int OwFolkWound(OwFolk *a, const OwPersona *p, int damage, uint32_t clock) {
  if (!a || a->died || (a->wound && clock - a->hurt < kFolkSafe)) return kWoundNone;
  int wound = Missing(a, clock) + damage;
  if (wound >= OwFolkMaxHp(p)) {
    *a = (OwFolk){.left = a->left, .home = a->home, .used = 1, .gen = a->gen, .away = a->away, .died = clock + 1};
    return kWoundDied;
  }
  a->wound = wound;
  a->hurt = clock;
  bool stand = p->fights && (OwFolkMaxHp(p) - wound) * 3 > OwFolkMaxHp(p);
  a->mode = stand ? kFolkFight : kFolkFlee;
  a->heat = 180;
  OwFolkEmote(a, stand ? kEmoteAnger : kEmoteFear);
  return kWoundHurt;
}

const OwStanding *OwStandingFind(const OwFolks *f, int32_t left) {
  for (uint32_t i = 0; i < f->villages; i++)
    if (f->village[i].left == left) return &f->village[i];
  return NULL;
}

bool OwHostile(const OwFolks *f, int player, int32_t left) {
  const OwStanding *s = OwStandingFind(f, left);
  return s && s->debt[player];
}

bool OwWarned(const OwFolks *f, int player, int32_t left, uint32_t clock) {
  const OwStanding *s = OwStandingFind(f, left);
  return s && s->warned[player] && clock - (s->warned[player] - 1) < kOwDayFrames;
}

uint32_t OwFine(const OwFolks *f, int player, int32_t left, int keys) {
  const OwStanding *s = OwStandingFind(f, left);
  return s ? s->debt[player] * (100u + 40 * keys) : 0;
}

// Oldest first. A full list forgets the oldest village nobody is at odds with, or else the oldest quarrel.
static OwStanding *StandingGet(OwFolks *f, int32_t left) {
  OwStanding *s = (OwStanding *)OwStandingFind(f, left);
  if (s) return s;
  if (f->villages == kStandingMax) {
    int old = 0;
    for (int i = kStandingMax - 1; i >= 0; i--) {
      int debt = 0;
      for (int p = 0; p < kOwPlayers; p++) debt |= f->village[i].debt[p];
      if (!debt) old = i;
    }
    memmove(&f->village[old], &f->village[old + 1], (kStandingMax - 1 - old) * sizeof(*s));
    f->villages--;
  }
  s = &f->village[f->villages++];
  *s = (OwStanding){.left = left};
  return s;
}

bool OwBlame(OwFolks *f, uint64_t seed, int32_t left, int home, int count, unsigned witnesses, int player, bool died, uint32_t clock) {
  enum { kPurses = 5, kMostPurses = 25, kOneBlow = 60 };
  OwStanding *s = StandingGet(f, left);
  bool warned = OwWarned(f, player, left, clock), was = s->debt[player] != 0;
  if (died)
    s->debt[player] = s->debt[player] < kPurses ? kPurses : s->debt[player] > kMostPurses - kPurses ? kMostPurses : s->debt[player] + kPurses;
  else if (!was && warned && clock - (s->warned[player] - 1) >= kOneBlow)  // One bomb or swing that hits two is one blow.
    s->debt[player] = 1;
  if (!warned) s->warned[player] = clock + 1;
  bool turned = !was && s->debt[player];
  if (turned) s->since[player] = clock + 1;
  for (int i = 0; i < count; i++) {
    bool lost = died && i != home && OwFolkFriend(seed, left, i, count) == home;
    OwFolk *a = lost ? OwFolkGet(f, left, i) : OwFolkFind(f, left, i);
    if (!a || a->died) continue;
    if (lost) a->grudge |= 1 << player;
    OwFolkWarm(a, player, i == home ? -10 : lost ? -30 : !(witnesses >> i & 1) ? 0 : died ? -15 : -4);
  }
  return turned;
}

void OwMakePeace(OwFolks *f, int player, int32_t left, uint32_t clock) {
  OwStanding *s = (OwStanding *)OwStandingFind(f, left);
  if (!s || !s->debt[player]) return;
  s->debt[player] = 0;
  s->warned[player] = 0;
  s->since[player] = clock + 1;
}
