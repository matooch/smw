#include "ow_folk_game.h"
#include <stdio.h>
#include <stdlib.h>
#include "common_rtl.h"
#include "consts.h"
#include "coop.h"
#include "funcs.h"
#include "ow_bomb.h"
#include "ow_enemy.h"
#include "ow_haunt_game.h"
#include "ow_house.h"
#include "ow_items.h"
#include "ow_lesson.h"
#include "ow_level.h"
#include "ow_slope.h"
#include "ow_rng.h"
#include "ow_spawn.h"
#include "ow_trade.h"
#include "ow_voice.h"
#include "ow_zones.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kNormalSlots = 12, kOnceASwing = 1 << 14, kBreadItem = 114 };

static bool Log(void) {
  static int enabled = -1;
  if (enabled < 0) enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// SMW_OW_FRAIL=n (debug, ticket 160): enemies hurt villagers n times as much, so a scripted raid can kill one.
static int Frail(void) {
  static int n = -1;
  if (n < 0) n = getenv("SMW_OW_FRAIL") ? atoi(getenv("SMW_OW_FRAIL")) : 1;
  return n;
}

static int Slots(void) { return g_simultaneous_coop ? OwZoneSlots() : 1; }
static OwRaid *RaidOn(void) {
  uint32_t phase = g_ow.clock % kOwDayFrames;
  OwRaid *r = phase < kRaidDusk ? NULL : OwRaidFind(&g_ow.raids, g_ow.town.left, g_ow.clock / kOwDayFrames + 1);
  return r && r->survivors ? r : NULL;
}
static bool OnGuard(const OwNpc *a) {
  const OwJob *j = OwJobOf(&g_ow.jobs, g_ow.town.left, a->home);
  return j && j->job == kJobGuard;
}

static bool Out(const OwNpc *a) { return a->state != kNpcGone && a->state != kNpcInside; }

// Window pixels: a villager's left edge and the floor under them.
static int NpcX(const OwNpc *a) { return (g_ow.town.left - g_ow.window_x0) * 16 + a->x; }
int OwFolkFloor(const OwNpc *a) {
  int px = a->x + 8;
  int slope = OwSlopeAt(g_ow.town.left + OwTileOf(px), a->floor);
  return (a->floor - g_ow.window_y0) * 16 + (slope ? OwSlopeDrop(slope, px) : 0);
}

// Pixels from a villager to a living player, or a large number.
static int PlayerNear(int slot, const OwNpc *a, int tall) {
  if (!SmwCoopPlayerAlive(slot) || *SmwPlayerCtxByte(slot, &player_current_state)) return 1 << 20;
  int dx = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) - NpcX(a);
  int dy = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32 - OwFolkFloor(a);
  return abs(dy) > tall ? 1 << 20 : abs(dx);
}

// The town of players that g_ow.town is, or NULL: a village.
static OwTownSite *Own(void) {
  int i = OwTownOf(&g_ow.towns, g_ow.town.left);
  return i < 0 ? NULL : &g_ow.towns.site[i];
}

// The doorstep and its grave stay put even when the resident walks uphill.
int OwFolkDoorFloor(const OwNpc *a) {
  const OwTownSite *site = OwSlopesEnabled() ? Own() : NULL;
  return site && site->home[a->home].state == kHomeLived ? site->home[a->home].floor : a->floor;
}

int OwFolkLevel(int player, const OwNpc *a) {
  return OwLevelOf(OwFolkPoints(&g_ow.folks, g_ow.town.left, a->home, player));
}

int OwFolkTrust(int player, const OwNpc *a) {
  return OwTrust(g_ow.rules, OwFolkFind(&g_ow.folks, g_ow.town.left, a->home), player, Own() && Own()->founder == (uint32_t)player);
}

int OwFolkGoods(int player, const OwNpc *a) {
  if (!g_ow.rules || !a || a->id == kOwCaveTrader) return 0;
  int trust = OwFolkTrust(player, a);
  return trust ? trust : 1;
}

OwQuestEntry *OwFolkAsk(int player, const OwNpc *a) {
  int left = g_ow.town.left, tier = OwFolkTrust(player, a) + 1;
  OwQuestEntry *e = OwQuestFind(&g_ow.quests, player, left, a->home);
  if (e || tier > 4 || a->id == kOwCaveTrader) return e;
  OwFolk *f = OwFolkGet(&g_ow.folks, left, a->home);
  if (!f || !OwQuestTake(&g_ow.quests, player, left, a->home, a->role, tier, f->gen)) return NULL;
  e = OwQuestFind(&g_ow.quests, player, left, a->home);
  if (Log()) {
    char text[32];
    OwQuestText(OwQuestOf(g_ow.seed, e), text, sizeof(text));
    printf("ow quest f%u p%d takes home %d of %d tier %d: %s\n", g_ow.clock, player, a->home, left, tier, text), fflush(stdout);
  }
  return e;
}

// What was asked for is done: they trust this player one step further.
static bool Fulfil(int player, const OwNpc *a, OwQuestEntry *e, OwTalk *talk, int cursor) {
  OwFolk *f = OwFolkGet(&g_ow.folks, g_ow.town.left, a->home);
  if (!f) return false;
  f->tier[player] = e->tier;
  OwFolkWarm(f, player, 12);
  OwQuestDrop(e);
  io_sound_ch3 = 0x29;  // The "correct" jingle.
  if (Log()) printf("ow quest f%u p%d done, home %d of %d trusts %d\n", g_ow.clock, player, a->home, g_ow.town.left, f->tier[player]), fflush(stdout);
  *talk = (OwTalk){a->id, kOwDoneLine + a->who % 2, cursor};
  return true;
}

static int Have(int slot, const OwQuestEntry *e) {
  return OwQuestHave(OwQuestOf(g_ow.seed, e), &g_ow.story, &g_ow.inv[slot], e, OwZonePlayer(slot));
}

bool OwFolkWish(int slot, const OwNpc *a, OwTalk *talk) {
  int player = OwZonePlayer(slot);
  if (!g_ow.rules || a->id == kOwCaveTrader || OwRaidClosed(&g_ow.raids, g_ow.town.left, g_ow.clock)) return false;
  int trust = OwFolkTrust(player, a), line = kOwProgressLine;
  bool had = OwQuestFind(&g_ow.quests, player, g_ow.town.left, a->home);
  OwQuestEntry *e = OwFolkAsk(player, a);
  if (!e) {
    if (trust) return false;  // Nothing more to ask, or no room for it: their trade will do.
    line = kOwBusyLine;
  } else {
    OwQuest q = OwQuestOf(g_ow.seed, e);
    if (Have(slot, e) >= q.n) {
      if (q.kind != kQuestBring) return Fulfil(player, a, e, talk, 1);
      line = kOwGiveLine;
    } else if (!had) {
      line = kOwWishLine + a->who / 2 % 2;
    }
  }
  *talk = (OwTalk){a->id, line, trust > 0};
  return true;
}

bool OwFolkGiveQuest(int slot, const OwNpc *a, OwTalk *talk) {
  int player = OwZonePlayer(slot);
  OwQuestEntry *e = OwQuestFind(&g_ow.quests, player, g_ow.town.left, a->home);
  if (!e) return false;
  OwQuest q = OwQuestOf(g_ow.seed, e);
  if (q.kind != kQuestBring || Have(slot, e) < q.n) return false;
  OwInvRemove(&g_ow.inv[slot], q.what, q.n);
  return Fulfil(player, a, e, talk, 1);
}

static bool Damage(const OwNpc *a, int damage, int player) {
  if (!damage || (player >= 0 && g_ow.folks.spare)) return false;
  OwFolk *f = OwFolkGet(&g_ow.folks, g_ow.town.left, a->home);
  if (!f) return false;
  if (f->mode == kFolkCalm) f->x = a->x;
  OwPersona who = a->persona;
  int wound = OwFolkWound(f, &who, damage, g_ow.clock);
  if (!wound) return false;
  io_sound_ch1 = wound == kWoundDied ? 8 : 2;
  if (Log())
    printf("ow villager f%u village %d home %d hp %d by p%d%s\n", g_ow.clock, g_ow.town.left, a->home, wound == kWoundDied ? 0 : OwFolkHp(f, &who, g_ow.clock),
           player, wound == kWoundDied ? " died" : ""), fflush(stdout);
  if (player < 0) return true;
  unsigned witnesses = 0;
  for (int i = 0; i < g_ow.town.count; i++)
    if (Out(&g_ow.town.actors[i]) && abs(g_ow.town.actors[i].x - a->x) <= 160) witnesses |= 1u << i;
  if (OwBlame(&g_ow.folks, g_ow.seed, g_ow.town.left, a->home, g_ow.town.count, witnesses, player, wound == kWoundDied, g_ow.clock)) {
    if (Own() && Own()->founder == (uint32_t)player) {  // Nobody throws the founder out.
      OwStanding *us = (OwStanding *)OwStandingFind(&g_ow.folks, g_ow.town.left);
      us->debt[player] = us->since[player] = 0;
      return true;
    }
    g_ow.dialogue.player[player] = (OwTalk){0};
    if (Log()) printf("ow village f%u %d turns on p%d\n", g_ow.clock, g_ow.town.left, player), fflush(stdout);
  }
  return true;
}

static bool Hurt(const OwNpc *a, int damage, int player) {
  return Out(a) && Damage(a, damage, player);
}

bool OwFolkAttack(int slot, int damage, uint16_t *hits, OwToolRect box, uint8_t meant) {
  if (!g_ow.town.count || *hits & kOnceASwing) return false;
  int player = OwZonePlayer(slot);
  bool war = OwHostile(&g_ow.folks, player, g_ow.town.left);
  for (int i = 0; i < g_ow.town.count; i++) {
    const OwNpc *a = &g_ow.town.actors[i];
    int x = NpcX(a), floor = OwFolkFloor(a);
    if (!war && meant != kFolkAnyone && meant != i + 1) continue;
    if (x + 14 <= box.x || x + 2 >= box.x + box.w || floor <= box.y || floor - 26 >= box.y + box.h) continue;
    if (!Hurt(a, damage, player)) continue;
    *hits |= kOnceASwing;
    return true;
  }
  return false;
}

void OwFolkBlast(int slot, int x, int y, int damage) {
  for (int i = 0; i < g_ow.town.count; i++)
    if (OwInBlast(NpcX(&g_ow.town.actors[i]) - x * 16, OwFolkFloor(&g_ow.town.actors[i]) - 16 - y * 16))
      Hurt(&g_ow.town.actors[i], damage, OwZonePlayer(slot));
}

// Fighters leave a player alone who talks to someone, so the fine can be paid, and everyone while a raid is on.
static bool Wanted(int slot) {
  int player = OwZonePlayer(slot);
  return !g_ow.dialogue.player[player].line && OwHostile(&g_ow.folks, player, g_ow.town.left) && !RaidOn();
}

static bool Strikes(const OwNpc *a, int dx) {  // The frame the blow lands, on something dx pixels to the right.
  const OwFolk *f = OwFolkFind(&g_ow.folks, g_ow.town.left, a->home);
  return f && f->mode == kFolkFight && f->swing == kFolkStrike && abs(dx) <= kFolkReach + 8 && (dx < 0) == a->facing_left;
}

int OwFolkHitsPlayer(int slot) {
  if (!g_ow.town.count || !Wanted(slot)) return 0;
  for (int i = 0; i < g_ow.town.count; i++) {
    const OwNpc *a = &g_ow.town.actors[i];
    if (PlayerNear(slot, a, 24) >= 1 << 20 || !Strikes(a, (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) - NpcX(a))) continue;
    OwPersona who = a->persona;
    return OwFolkDamage(&who);
  }
  return 0;
}

// Each party takes the nearest occupied door, one raider per door. Progress
// stays with the house if the attacker dies. Only blows at the door count.
static void Siege(OwRaid *r) {
  // Indexed by keys. At 60 Hz even the fastest breach takes a full minute.
  static const struct { int parties, ticks; } siege[] = {
    {1, 9600}, {1, 9000}, {2, 5700}, {2, 5200},
    {2, 4900}, {5, 3800}, {5, 3600}, {5, 3600},
  };
  if (r->stepped == g_ow.clock) return;
  r->stepped = g_ow.clock;
  const OwTown *t = &g_ow.town;
  unsigned doors = 0, attackers = 0;
  for (int i = 0; i < t->count; i++) {
    const OwNpc *a = &t->actors[i];
    if (a->state == kNpcInside || (a->state == kNpcHurt && a->x == a->door)) doors |= 1u << i;
  }
  for (int k = 0; k < kNormalSlots; k++) {
    if (!g_ow.raider[k].member || spr_current_status[k] != 8 || g_ow.raider[k].state != kRaidWalk) continue;
    attackers |= 1u << k;
  }
  for (int n = 0; n < siege[r->keys].parties && doors && attackers; n++) {
    int best = 1 << 20, slot = 0, home = 0;
    for (int i = 0; i < t->count; i++) {
      if (!(doors & (1u << i))) continue;
      for (int k = 0; k < kNormalSlots; k++) {
        if (!(attackers & (1u << k)) || abs((int16)GetSprYPos(k) + 16 - OwFolkFloor(&t->actors[i])) > 32) continue;
        int d = abs((int16)GetSprXPos(k) - NpcX(&t->actors[i]));
        if (d < best) best = d, slot = k, home = i;
      }
    }
    if (best == 1 << 20) break;
    doors &= ~(1u << home);
    attackers &= ~(1u << slot);
    const OwNpc *a = &t->actors[home];
    if (!g_ow.raider[slot].banner) {
      int left = (int16)GetSprXPos(slot) > NpcX(a);
      spr_table157c[slot] = left;
      spr_xspeed[slot] = best < 4 ? 0 : left ? -16 : 16;
    }
    if (best > 40) continue;
    if (OwTileAt(t->left + OwTileOf(a->door), OwFolkDoorFloor(a) - g_ow.window_y0 - 1) == kMatDoorShut) continue;  // First they have to get it open (OwDoorStep).
    if (r->siege[home] < siege[r->keys].ticks) {
      if (++r->siege[home] < siege[r->keys].ticks) continue;
      if (Log()) printf("ow raid f%u breached home %d\n", g_ow.clock, home);
    }
    const OwEnemyDef *def = OwEnemyBySprite(spr_spriteid[slot]);
    if (def) Damage(a, def->damage * Frail(), -1);
  }
}

void OwFolkStep(void) {
  OwQuestSweep(&g_ow.quests, &g_ow.folks);
  const OwTown *town = &g_ow.town;
  OwRaid *raid = town->count ? RaidOn() : NULL;
  bool observed = false;
  for (int i = 0; i < town->count; i++) {
    const OwNpc *a = &town->actors[i];
    if (a->state == kNpcGone) continue;
    int x = NpcX(a), floor = OwFolkFloor(a), helper = 0, close = 1 << 20;
    int ally = -1, level = kLevelStranger, distance = 1 << 20;
    int width = (town->right - town->left) * 16;
    for (int p = 0; p < Slots(); p++) {
      int d = PlayerNear(p, a, 400);
      if (d < close) close = d, helper = p;
      if (!raid || d >= distance || PlayerNear(p, a, 128) != d) continue;
      int px = a->x + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) - x;
      int bond = OwFolkLevel(OwZonePlayer(p), a);
      if (px + 8 >= 0 && px + 8 < width + 16 && bond >= kLevelClose)
        ally = px, distance = d, level = bond;
    }
    // A bell reaches the far end of the village, but an empty zone cannot advance a siege.
    if (close > (raid ? width + 16 : 640)) continue;
    observed = true;
    OwPersona who = a->persona;
    bool fighter = who.fights, guard = a->state != kNpcInside && OnGuard(a);
    if (raid) {
      const OwFolk *resident = OwFolkFind(&g_ow.folks, town->left, i);
      fighter = OwFolkJoins(&who, level, a->hp, resident && resident->mode == kFolkFlee);
      if (!fighter) ally = -1;
    }
    int foe = kFoeNone, goal = 0, near = 1 << 20;
    for (int k = 0; k < kNormalSlots; k++) {
      const OwEnemyDef *def = OwEnemyBySprite(spr_spriteid[k]);
      int dx = (int16)GetSprXPos(k) - x, d = abs(dx), y = (int16)GetSprYPos(k);
      if (!spr_current_status[k] || !def || g_ow.ghost[k] || y >= floor + 8 || y <= floor - 56) continue;
      if (spr_current_status[k] != 8) {
        // OwEnemyHpStep clears the HP right after: seen here, the enemy went down just now. Whoever was near helped.
        OwFolk *f = spr_current_status[k] > 1 && g_ow.spr_hp[k] && d <= 72 && close <= 160 ? OwFolkFind(&g_ow.folks, town->left, i) : NULL;
        if (f && f->mode != kFolkCalm && OwFolkFirst(f, OwZonePlayer(helper), kDidSave, g_ow.clock)) {
          OwFolkEmote(f, kEmoteHeart);
          OwFolkWarm(f, OwZonePlayer(helper), 8);
        }
        continue;
      }
      if (d < 12 && y + 16 > floor - 26 && !(raid && a->state == kNpcScared)) Hurt(a, def->damage * Frail(), -1);
      if (Strikes(a, dx)) OwEnemyVillagerHit(k, OwFolkDamage(&who));
      if (raid && (!fighter || (ally >= 0 && abs(a->x + dx - ally) > 80))) continue;
      if (d <= ((fighter && g_ow.raider[k].member) || guard ? 160 : 72) && d < near) foe = kFoeEnemy, near = d, goal = a->x + dx;
    }
    for (int p = 0; p < Slots() && !foe; p++) {
      int d = PlayerNear(p, a, 48);
      if (d <= 96 && d < near && Wanted(p)) foe = kFoePlayer, near = d, goal = a->x + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) - x;
    }
    if (ally >= 0) {
      if (foe) foe = kFoeCover;
      else {
        foe = kFoeFollow;
        near = distance;
        goal = distance <= kFolkReach ? a->x : ally + (ally > a->x ? -kFolkReach : kFolkReach);
      }
    }
    if (!foe && raid) foe = fighter ? kFoeBell : kFoeShelter, near = UINT16_MAX, goal = a->x;
    if (!foe || (!raid && a->state == kNpcInside && !who.fights)) continue;
    OwFolk *f = OwFolkGet(&g_ow.folks, town->left, i);
    if (f) OwFolkAlarm(f, foe, goal, near);
  }
  if (raid && observed) Siege(raid);
}

void OwFolkTraded(int slot) {
  int player = OwZonePlayer(slot);
  const OwNpc *a = OwTownFind(&g_ow.town, g_ow.dialogue.player[player].npc);
  OwFolk *f = a ? OwFolkGet(&g_ow.folks, g_ow.town.left, a->home) : NULL;
  if (f && OwFolkFirst(f, player, kDidTrade, g_ow.clock)) OwFolkWarm(f, player, 2);
}

void OwFolkRaidWon(int slot) {
  int player = OwZonePlayer(slot);
  OwMakePeace(&g_ow.folks, player, g_ow.town.left, g_ow.clock);
  for (int i = 0; i < g_ow.town.count; i++) {
    OwFolk *f = g_ow.town.actors[i].state == kNpcGone ? NULL : OwFolkGet(&g_ow.folks, g_ow.town.left, i);
    OwFolkThankDefender(f, player);
  }
}

static int Give(OwFolk *f, const OwPersona *who, int player, OwInv *v) {
  uint8_t item = OwInvSelectedItem(v), kind = OwItem(item)->kind;
  int worth = OwPrice(item, false, 0) / 2;  // Not what traders pay: that is nothing for sand or clay.
  if (!f || !worth || kind == kKindTool || kind == kKindKey) return kOwKeepLine;
  if (!OwFolkFirst(f, player, kDidGift, g_ow.clock)) return kOwEnoughLine;
  OwInvTakeSelected(v);
  int points = item == who->likes ? 12 : item == who->dislikes ? -6 : worth >= 4 ? 3 : 1;
  OwFolkWarm(f, player, points);
  if (points != 1 && points != 3) OwFolkEmote(f, points > 0 ? kEmoteHeart : kEmoteSad);
  if (Log()) printf("ow gift f%u p%d item %d to home %d: %+d, now %d\n", g_ow.clock, player, item, f->home, points, f->points[player]), fflush(stdout);
  return points == 12 ? kOwLovedLine + who->trait[0] : points < 0 ? kOwHatedLine : kOwThanksLine;
}

static bool SmallGift(const OwNpc *a, const OwPersona *who, int level, OwInv *v) {
  static const uint8_t gifts[2][kNpcRoles] = {{kOwItemTorch, kMatCoal, kOwItemTorch, kOwItemMushroom}, {kOwItemGlass, kMatIron, kOwItemBomb, kOwItemFlower}};
  uint32_t roll = OwHash3(g_ow.seed + 163, (int)a->who, g_ow.clock / kOwDayFrames);
  return level >= kLevelFriend && roll % (OwHasTrait(who, kTraitGenerous) ? 2 : 4) == 0 && OwInvAdd(v, gifts[level >= kLevelClose][a->role]);
}

void OwFolkTalk(int slot, const OwNpc *a, bool give) {
  int player = OwZonePlayer(slot), left = g_ow.town.left;
  OwTalk *talk = &g_ow.dialogue.player[player];
  uint32_t clock = a->id == kOwCaveTrader ? 0 : g_ow.clock;
  if (OwHostile(&g_ow.folks, player, left)) {
    *talk = (OwTalk){a->id, kOwOutLine, 0};
    return;
  }
  OwTalkMood mood = {.who = a->persona, .level = OwFolkLevel(player, a), .ending = g_ow.story.bowser_beaten,
                     .newcomer = a->graves && !OwFolkPoints(&g_ow.folks, left, a->home, player)};
  bool asleep = OwIsNight(clock) && !OwHasTrait(&mood.who, kTraitNightOwl) && !OnGuard(a);
  OwFolk *f = asleep ? NULL : OwFolkGet(&g_ow.folks, left, a->home);
  if (give && !asleep && OwInvSelectedItem(&g_ow.inv[slot])) {
    *talk = (OwTalk){a->id, Give(f, &mood.who, player, &g_ow.inv[slot]), 0};
    return;
  }
  if (f && f->wound && OwFolkHp(f, &mood.who, g_ow.clock) < OwFolkMaxHp(&mood.who) && OwWarned(&g_ow.folks, player, left, g_ow.clock)) {
    *talk = (OwTalk){a->id, kOwHurtLine, 0};
    return;
  }
  if (Own() && !asleep) {
    const OwResident *r = &Own()->home[a->home];
    OwRoom room;
    int needs = OwHouseCheck(&g_ow.edits, g_ow.seed, r->bed_x, r->bed_y, &room);
    if (needs) {
      *talk = (OwTalk){a->id, kOwHouseLine, needs};
      return;
    }
  }
  const OwJob *job = Own() && !asleep ? OwJobOf(&g_ow.jobs, left, a->home) : NULL;
  if (job && job->stop) {
    *talk = (OwTalk){a->id, kOwStopLine, 0};
    return;
  }
  if (f) mood.news = OwTalkNews(f, player, &g_ow.story, g_ow.clock);
  bool first = f && OwFolkFirst(f, player, kDidTalk, g_ow.clock);
  if (first) {
    OwFolkWarm(f, player, OwHasTrait(&mood.who, kTraitCheerful) ? 3 : 2);
    mood.page = SmallGift(a, &mood.who, mood.level, &g_ow.inv[slot]) ? kPageGift :
                mood.level == kLevelBest ? kPageBest : mood.level == kLevelClose ? kPageClose : kPageNone;
  }
  // Ticket 234: an innkeeper who knows a player well enough gives a loaf a day. They have no shop, so the trade flag is free.
  if (g_ow.rules && f && !asleep && a->role == kNpcInnkeeper && OwFolkTrust(player, a) >= 2 && !(f->day == g_ow.clock / kOwDayFrames + 1 && f->did[player] & kDidTrade) &&
      OwInvAdd(&g_ow.inv[slot], kBreadItem)) {
    OwFolkFirst(f, player, kDidTrade, g_ow.clock);
    mood.page = kPageGift;
  }
  int friend = OwFolkFriend(g_ow.seed, left, a->home, g_ow.town.count);
  if (friend >= 0 && g_ow.town.actors[friend].state == kNpcGone && g_ow.town.actors[friend].graves && mood.page != kPageGift) mood.page = kPageLost;
  OwTalkStart(&g_ow.dialogue, player, left, a, clock, &mood);
  if (first && !mood.news && OwHauntSpeaks(a)) talk->line = kOwHauntLine + a->who % 3;
  // Ticket 268: the guide speaks about each lesson once, then as ever.
  uint8_t *lesson = &g_ow.lesson[player];
  if (*lesson && !(*lesson & kLessonTold) && a->role == kNpcGuide && !asleep && !mood.news && mood.page != kPageGift) {
    int step = *lesson;
    *talk = (OwTalk){a->id, OwLessonLine(step), 0};
    *lesson = step == kLessonTalk ? kLessonDig | kLessonTold : step | kLessonTold;  // The first talk ends with what to dig.
    OwInv *v = &g_ow.inv[slot];
    if (step == kLessonTorch && !OwInvCount(v, kMatCoal) && OwInvAdd(v, kOwItemTorch)) {
      for (int i = 0; i < 3; i++) OwInvAdd(v, kOwItemTorch);
      talk->line = kOwLessonLine + 15;
    }
  }
}

int OwFolkInviteTo(int player, const OwNpc *a) {
  if (Own() || a->id == kOwCaveTrader || OwFolkLevel(player, a) < kLevelFriend) return -1;
  return OwInviteTo(&g_ow.towns, player, g_ow.town.left, a->home);
}

bool OwFolkInvite(int player, const OwNpc *a) {
  int to = OwFolkInviteTo(player, a);
  if (to < 0) return false;
  const OwFolk *folk = OwFolkGet(&g_ow.folks, g_ow.town.left, a->home);
  if (!folk) return false;
  OwInvite(&g_ow.towns.site[to], g_ow.town.left, a->home, g_ow.town.count, folk->gen);
  if (Log()) printf("ow invite f%u p%d home %d of %d to town %d\n", g_ow.clock, player, a->home, g_ow.town.left, to), fflush(stdout);
  return true;
}

// Ticket 237: somebody may move into the first village.
static void SettleMorning(uint32_t day) {
  OwSettle *s = &g_ow.settle;
  if (!s->here) return;
  OwVillage v = OwVillageAt(g_ow.seed, s->left);
  int count = v.count > 5 ? 5 : v.count;
  OwSettleWhy why = {.key = g_ow.story.beaten != 0};
  for (int h = 0; h < count; h++) {
    const OwFolk *f = OwFolkFind(&g_ow.folks, s->left, h);
    int done = 0;
    for (int p = 0; f && p < kOwPlayers; p++) done = f->tier[p] > done ? f->tier[p] : done;
    why.quests += done;
    why.died |= f && f->died && (f->died - 1) / kOwDayFrames + 1 >= day;
  }
  unsigned claimed = 0;
  for (int p = 0; p < kOwPlayers; p++)
    if (g_ow.claims.house[p] && g_ow.claims.left[p] == s->left) claimed |= 1u << (g_ow.claims.house[p] - 1);
  for (int x = v.left - 24; !why.station && x <= v.right + 24; x++)  // Only what a player put there is in the store.
    for (int y = v.floor - 12; y <= v.floor + 12; y++) {
      uint8_t tile;
      why.station |= OwStoreFind(&g_ow.edits, x, y, &tile) && (tile == kMatBench || tile == kMatFurnace);
    }
  if (!OwSettleMorning(s, count, claimed, why, day)) return;
  io_sound_ch3 = 0x29;  // The jingle of good news.
  if (Log())
    printf("ow settle day %u home %d moves in, quests %d\n", day, s->news - 1, why.quests), fflush(stdout);
}

// Follow a patrol from the door. A row change is legal only across
// the low end of a ramp. Reuse the same rule for reach and for feet.
static int WalkFloor(int x, int y, int d) {
  if (OwSlopeAt(x, y) == d) return y + 1;
  if (OwSlopeAt(x + d, y - 1) == -d) return y - 1;
  return y;
}

static int WalkReach(const OwResident *r, int d) {
  int x = r->door_x, y = r->floor;
  for (int i = 0; i < kTownWalk; i++) {
    y = WalkFloor(x, y, d);
    x += d;
    int row = y - g_ow.window_y0;
    int ground = OwTileAt(x, row), feet = OwTileAt(x, row - 1), head = OwTileAt(x, row - 2);
    if ((OwPassable(ground) && !OwOneWay(ground)) || OwLiquid(feet) ||
        (!OwPassable(feet) && !OwDoor(feet)) || (!OwPassable(head) && !OwDoor(head))) return i * d;
  }
  return kTownWalk * d;
}

void OwFolkFollowSlopes(void) {
  if (!OwSlopesEnabled() || !g_ow.town.count || !Own()) return;
  for (int i = 0; i < g_ow.town.count; i++) {
    OwNpc *a = &g_ow.town.actors[i];
    if (a->state == kNpcGone) continue;
    int from = OwTileOf(a->door), to = OwTileOf(a->x + 8), d = to > from ? 1 : -1;
    for (int x = from; x != to; x += d)
      a->floor = WalkFloor(g_ow.town.left + x, a->floor, d);
  }
}

// Every town's morning, one a frame, by the first zone.
void OwTownStep(void) {
  uint32_t day = g_ow.clock / kOwDayFrames;
  OwTownSite *here = g_ow.town.count ? Own() : NULL;
  for (int h = 0; here && h < kTownHomes && g_ow.clock % (kOwDayFrames / 100) == 0; h++)  // They notice what was built at their door.
    if (here->home[h].state == kHomeLived) {
      OwResident *r = &here->home[h];
      if (OwSlopesEnabled()) {
        r->west = WalkReach(r, -1);
        r->east = WalkReach(r, 1);
      } else {
        OwTownWalk(&g_ow.edits, g_ow.seed, r);
      }
    }
  if (!OwPrimaryZone()) return;
  for (uint32_t i = 0; i < g_ow.towns.count; i++) {
    OwTownSite *s = &g_ow.towns.site[i];
    if (s->day == day) continue;
    if (!g_ow_zones) OwFlushWindow();  // Zones already journal each edit.
    OwTownMorning(&g_ow.towns, i, &g_ow.folks, &g_ow.edits, &g_ow.farm, &g_ow.beds, g_ow.seed, g_ow.clock);
    if (Log()) {
      printf("ow town f%u day %u town %d level %d news %d homes", g_ow.clock, day, i, s->level, s->news);
      for (int h = 0; h < kTownHomes; h++) printf(" %d:%d,%d bad %d", s->home[h].state, s->home[h].from, s->home[h].home, s->home[h].bad);
      printf("\n"), fflush(stdout);
    }
    return;
  }
  if (g_ow.towns.haunts.day == day) return;
  if (!g_ow_zones) OwFlushWindow();
  OwHauntMorningStep();
  SettleMorning(day);
}

bool OwHomeOpen(int player) {
  return g_ow.claims.house[player] && !OwHostile(&g_ow.folks, player, g_ow.claims.left[player]);
}

bool OwBedOpen(int player) {
  if (!g_ow.beds.valid[player]) return false;
  int x = g_ow.beds.x[player];
  OwVillage v = g_ow.beds.y[player] > 200 ? OwOutpostAt(g_ow.seed, x) : OwSettlementAt(&g_ow.towns, g_ow.seed, x);
  return !v.count || !OwHostile(&g_ow.folks, player, v.left);
}

// Ticket 212: the blips of every talk in the zone. Every talk counts its own 6-frame steps in its
// voice byte and OwVoice is pure in (npc, line, voice), so a rollback replay sounds the same; the
// sound is not part of the simulation. A sound already set this frame (OwFolkStep, the raid, a
// menu) wins, and the first talk to speak takes the channel.
void OwVoiceStep(void) {
  for (int p = 0; p < Slots(); p++) {
    OwTalk *talk = &g_ow.dialogue.player[OwZonePlayer(p)];
    if (!OwVoiceLine(talk->line)) continue;
    uint32_t sound = OwVoice(talk->npc, (uint8_t)talk->line, talk->voice);
    if (sound && !io_sound_ch3) {
      io_sound_ch3 = sound;
      if (Log())
        printf("ow voice f%u p%d npc %u line %u blip %u step %u\n", g_ow.clock, OwZonePlayer(p), talk->npc, talk->line,
               sound, talk->voice), fflush(stdout);
    }
    if (++talk->voice >= kOwVoiceStep * kOwVoiceBlips)
      talk->voice = 0;  // The line goes quiet: the countdown wraps, not the blips (OwVoice stops at kOwVoiceBlips).
  }
}
