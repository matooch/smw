#include "ow_yoshi.h"
#include <stddef.h>
#include <stdlib.h>
#include "ow_farm.h"
#include "ow_rng.h"

static const char *const kNames[kYoshiNames] = {
  "Pip", "Bramble", "Noodle", "Clover", "Biscuit", "Dumpling", "Pickle", "Sprout", "Muffin", "Tumble", "Waffle", "Acorn",
  "Bobbin", "Pudding", "Marble", "Thistle", "Nugget", "Fern", "Turnip", "Button", "Radish", "Pebble", "Truffle", "Hiccup",
  "Mochi", "Barley", "Gumbo", "Poppy", "Crumpet", "Ziggy", "Olive", "Bumble",
};

const char *OwYoshiName(const OwYoshi *a) { return kNames[a->name % kYoshiNames]; }

const char *OwYoshiTrait(const OwYoshi *a) {
  static const char *const names[kYoshiTraits] = {"quick", "strong", "hungry"};
  return names[a->trait % kYoshiTraits];
}

OwYoshi *OwYoshiFind(OwYoshis *t, uint32_t id) {
  for (int i = 0; i < kYoshiMax; i++)
    if (t->rec[i].stage && t->rec[i].id == id) return &t->rec[i];
  return NULL;
}

OwYoshi *OwYoshiAway(OwYoshis *t, int owner) {
  for (int i = 0; i < kYoshiMax; i++)
    if (t->rec[i].stage == kYoshiGrown && t->rec[i].place != kYoshiAtHome && t->rec[i].owner == owner) return &t->rec[i];
  return NULL;
}

OwYoshi *OwYoshiEggAt(OwYoshis *t, int x, int y) {
  for (int i = 0; i < kYoshiMax; i++)
    if (t->rec[i].stage == kYoshiEgg && t->rec[i].home_x == x && t->rec[i].home_y == y) return &t->rec[i];
  return NULL;
}

int OwYoshiHousehold(const OwYoshis *t, int x, int y) {
  int n = 0;
  for (int i = 0; i < kYoshiMax; i++) {
    const OwYoshi *a = &t->rec[i];
    n += OwYoshiAlive(a) && abs(a->home_x - x) <= kYoshiReach && abs(a->home_y - y) <= kYoshiRows;
  }
  return n;
}

void OwYoshiHome(OwYoshi *a) {
  a->flee = 0;
  a->place = kYoshiAtHome;
  a->x = a->home_x * 16 + 8, a->y = a->home_y * 16 + 16;
  a->vy = 0;
}

OwYoshi *OwYoshiLay(OwYoshis *t, uint64_t seed, int owner, int x, int y, uint32_t clock) {
  OwYoshi *a = NULL;
  for (int i = 0; i < kYoshiMax; i++) {
    OwYoshi *b = &t->rec[i];
    if (!b->stage) {
      a = b;
      break;
    }
    if (b->stage == kYoshiDead && (!a || b->hurt < a->hurt)) a = b;
  }
  if (!a) return NULL;
  uint32_t id = ++t->last_id, roll = OwHash3(seed + 171, 0, 0);
  *a = (OwYoshi){.id = id, .born = OwYoshiDay(clock) + kYoshiHatchDays, .home_x = x, .home_y = y, .stage = kYoshiEgg, .owner = owner};
  // They take turns, so a pen has every color and no name twice.
  a->color = (roll + id) % kYoshiColors;
  a->name = ((roll >> 8) + id * 7) % kYoshiNames;
  a->trait = OwHash3(seed + 171, (int32_t)id, 1) % kYoshiTraits;
  OwYoshiHome(a);
  return a;
}

bool OwYoshiHatch(OwYoshi *a, uint32_t clock) {
  if (a->stage != kYoshiEgg || OwYoshiDay(clock) < a->born) return false;
  a->stage = kYoshiBaby;
  return true;
}

int OwYoshiFeed(OwYoshi *a, int item, uint32_t clock) {
  uint32_t day = OwYoshiDay(clock);
  if ((a->stage != kYoshiBaby && a->stage != kYoshiGrown) || (!OwFoodHeal(item) && item != kYoshiHatchFeed)) return kFeedNo;
  if (a->stage == kYoshiBaby) {
    if (a->fed == day + 1) return kFeedFull;
    a->fed = day + 1;
    if (++a->meals < kYoshiMeals) return kFeedYes;
    a->stage = kYoshiGrown;
    a->fed = day + 1;
    return kFeedGrown;
  }
  int health = OwYoshiHealth(a, clock), max = OwYoshiMaxHp(a);
  unsigned days = OwYoshiDays(a);
  if (!a->flee && OwYoshiFood(a, clock) == (int)days && health == max) return kFeedFull;
  a->flee = 0;
  if (a->fed < day) a->fed = day;
  a->fed += item == kYoshiHatchFeed ? days : 1;
  if (a->fed > day + days) a->fed = day + days;
  health += item == kYoshiHatchFeed ? max : OwFoodHeal(item);
  a->wound = health > max ? 0 : max - health;
  a->hurt = clock;
  return kFeedYes;
}

int OwYoshiFood(const OwYoshi *a, uint32_t clock) {
  uint32_t day = OwYoshiDay(clock);
  return a->stage == kYoshiGrown && a->fed > day ? (int)(a->fed - day) : 0;
}

int OwYoshiHealth(const OwYoshi *a, uint32_t clock) {
  if (!OwYoshiAlive(a)) return 0;
  uint32_t healed = (clock - a->hurt) / kYoshiHealFrames;
  return healed >= a->wound ? OwYoshiMaxHp(a) : OwYoshiMaxHp(a) - a->wound + (int)healed;
}

bool OwYoshiWound(OwYoshi *a, int damage, uint32_t clock) {
  if (!OwYoshiAlive(a)) return false;
  int health = OwYoshiHealth(a, clock) - damage;
  // The first critical hit gives the rider a rescue window, even on overkill.
  if (health <= 3 && (a->place == kYoshiRidden || (a->place == kYoshiOut && !a->flee && health > 0))) {
    if (health < 1) health = 1;
    a->place = kYoshiOut;
    a->flee = kYoshiRunFrames;
  }
  a->hurt = clock;
  a->wound = health > 0 ? OwYoshiMaxHp(a) - health : OwYoshiMaxHp(a);
  if (health > 0) return false;
  a->stage = kYoshiDead;
  a->flee = 0;
  a->place = kYoshiAtHome;
  return true;
}

bool OwYoshiTick(OwYoshi *a) {
  if (a->cooldown) a->cooldown--;
  if (!a->flee || --a->flee) return false;
  OwYoshiHome(a);
  a->walking = a->emote_left = 0;  // Its wounds stay: letting it run is no cure.
  return true;
}

bool OwYoshiBite(OwYoshi *a) {
  if (a->place != kYoshiRidden || a->trait != kYoshiHungry || a->cooldown) return false;
  a->cooldown = kYoshiBiteFrames;
  return true;
}

bool OwYoshiRename(OwYoshi *a, int player, int x, bool right) {
  if (a->owner != player || a->place != kYoshiAtHome || (a->stage != kYoshiBaby && a->stage != kYoshiGrown) ||
      (a->x != x && (a->x > x) != right)) return false;
  a->name = (a->name + 1) % kYoshiNames;
  return true;
}

const char *OwYoshiCheck(const OwYoshis *t) {
  for (int i = 0; i < kYoshiMax; i++) {
    const OwYoshi *a = &t->rec[i];
    if (!a->stage) continue;
    if (!a->id || a->id > t->last_id || a->stage > kYoshiDead || a->place > kYoshiRidden || a->owner >= kOwPlayers || a->color >= kYoshiColors ||
        a->trait >= kYoshiTraits || a->name >= kYoshiNames || a->wound > OwYoshiMaxHp(a) || (a->stage != kYoshiDead && a->wound == OwYoshiMaxHp(a)) ||
        a->cooldown > kYoshiBiteFrames || a->flee > kYoshiRunFrames || (a->flee && a->place != kYoshiOut) ||
        a->meals > kYoshiMeals || (a->stage == kYoshiGrown) > (a->meals == kYoshiMeals) || (a->place && a->stage != kYoshiGrown))
      return "bad Yoshi";
    for (int j = 0; j < i; j++) {
      const OwYoshi *b = &t->rec[j];
      if (!b->stage) continue;
      if (b->id == a->id) return "two Yoshis with one id";
      if (a->place && b->place && a->owner == b->owner) return "two Yoshis out with one player";
    }
  }
  return NULL;
}
