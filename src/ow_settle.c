#include "ow_settle.h"
#include "ow_npc.h"
#include "ow_rng.h"

enum { kSettleTrader = 0, kSettleSmith = 1, kSettleGuide = 2, kSettleInnkeeper = 3, kSettlePatience = 3 };

int OwSettleStart(int count) {
  return count > kSettleInnkeeper ? 1 << kSettleGuide | 1 << kSettleInnkeeper : (1 << kSettleGuide | 1 << kSettleTrader) & ((1 << count) - 1);
}

int OwSettleRole(const OwSettle *s, int home) {
  if (s->trader == home + 1) return kNpcTrader;
  if (s->smith == home + 1) return kNpcSmith;
  return home % kNpcRoles;
}

bool OwSettleMorning(OwSettle *s, int count, unsigned claimed, OwSettleWhy why, uint32_t day) {
  if (why.died || day <= s->day) return false;
  // Trader, innkeeper, smith, then the rest.
  static const uint8_t order[] = {kSettleTrader, kSettleInnkeeper, kSettleSmith, 2, 4};
  unsigned taken = s->here | claimed;
  int first = -1, pick = -1;
  for (int k = 0; k < (int)sizeof(order) && pick < 0; k++) {
    int home = order[k], at = home;
    if (home >= count) continue;
    bool trade = home == kSettleTrader, smith = home == kSettleSmith;
    if (trade && (s->trader || s->here & 1)) continue;
    if (smith && (s->smith || s->here & 2)) continue;
    if (!trade && !smith && taken >> home & 1) continue;
    if ((trade || smith) && taken >> home & 1) {  // Their house is a player's: another free one.
      at = -1;
      for (int i = count - 1; i >= 0 && at < 0; i--)
        if (!(taken >> i & 1) && i != kSettleTrader && i != kSettleSmith && i != kSettleInnkeeper) at = i;
      if (at < 0) continue;
    }
    bool ready = trade ? why.quests >= 1 : home == kSettleInnkeeper ? why.quests >= 3 : smith ? why.quests >= 3 || why.station : why.key;
    int slot = home << 4 | at;
    if (first < 0) first = slot;
    if (ready) pick = slot;
  }
  if (pick < 0 && day - s->day >= kSettlePatience) pick = first;
  if (pick < 0) return false;
  int home = pick >> 4, at = pick & 15;
  if (at != home) *(home == kSettleTrader ? &s->trader : &s->smith) = at + 1;
  s->here |= 1 << at;
  s->news = at + 1;
  s->day = day;
  return true;
}

int OwSettleDistant(uint64_t seed, int32_t left, int count, int distance) {
  int half = (count + 1) / 2 < 2 ? 2 : (count + 1) / 2;
  int n = distance <= 500 ? half : distance >= 1500 ? count : half + ((count - half) * (distance - 500) + 500) / 1000;
  if (n > count) n = count;
  int mask = 0, have = 0;
  if (distance >= 800) mask = 1, have = 1;  // Far enough out there is always trade.
  while (have < n) {  // The same order at every distance, so nobody is there only near by.
    int best = -1;
    uint32_t low = 0;
    for (int i = 0; i < count; i++) {
      uint32_t h = OwHash3(seed, left, 2360 + i);
      if (!(mask >> i & 1) && (best < 0 || h < low)) best = i, low = h;
    }
    mask |= 1 << best;
    have++;
  }
  return mask;
}
