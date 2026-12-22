#include "ow_folk_game.h"
#include <stdio.h>
#include <stdlib.h>
#include "common_rtl.h"
#include "consts.h"
#include "coop.h"
#include "funcs.h"
#include "ow_bomb.h"
#include "ow_enemy.h"
#include "ow_items.h"
#include "ow_rng.h"
#include "ow_spawn.h"
#include "ow_trade.h"
#include "ow_zones.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kNormalSlots = 12, kOnceASwing = 1 << 14 };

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
static bool RaidOn(void) {
  uint32_t phase = g_ow.clock % kOwDayFrames;
  const OwRaid *r = phase < kRaidDusk ? NULL : OwRaidFind(&g_ow.raids, g_ow.town.left, g_ow.clock / kOwDayFrames + 1);
  return r && r->survivors;
}
static bool Out(const OwNpc *a) { return a->state != kNpcGone && a->state != kNpcInside; }

// Window pixels: a villager's left edge and the floor under them.
static int NpcX(const OwNpc *a) { return (g_ow.town.left - g_ow.window_x0) * 16 + a->x; }
static int Floor(void) { return (g_ow.town.floor - g_ow.window_y0) * 16; }

// Pixels from a villager to a living player, or a large number.
static int PlayerNear(int slot, const OwNpc *a, int tall) {
  if (!SmwCoopPlayerAlive(slot) || *SmwPlayerCtxByte(slot, &player_current_state)) return 1 << 20;
  int dx = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) - NpcX(a);
  int dy = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32 - Floor();
  return abs(dy) > tall ? 1 << 20 : abs(dx);
}

static int Gen(const OwNpc *a) { return a->graves - (a->state == kNpcGone); }

OwPersona OwFolkPersona(const OwNpc *a) {
  return OwPersonaOf(g_ow.seed, g_ow.town.left, a->home, g_ow.town.count, Gen(a));
}

int OwFolkLevel(int player, const OwNpc *a) {
  return OwLevelOf(OwFolkPoints(&g_ow.folks, g_ow.town.left, a->home, player));
}

static bool Hurt(const OwNpc *a, int damage, int player) {
  if (!Out(a) || !damage || (player >= 0 && g_ow.folks.spare)) return false;
  OwFolk *f = OwFolkGet(&g_ow.folks, g_ow.town.left, a->home);
  if (!f) return false;
  if (f->mode == kFolkCalm) f->x = a->x;
  OwPersona who = OwFolkPersona(a);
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
    g_ow.dialogue.player[player] = (OwTalk){0};
    if (Log()) printf("ow village f%u %d turns on p%d\n", g_ow.clock, g_ow.town.left, player), fflush(stdout);
  }
  return true;
}

bool OwFolkAttack(int slot, int damage, uint16_t *hits, OwToolRect box, uint8_t meant) {
  if (!g_ow.town.count || *hits & kOnceASwing) return false;
  int player = OwZonePlayer(slot), floor = Floor();
  bool war = OwHostile(&g_ow.folks, player, g_ow.town.left);
  for (int i = 0; i < g_ow.town.count; i++) {
    const OwNpc *a = &g_ow.town.actors[i];
    int x = NpcX(a);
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
    if (OwInBlast(NpcX(&g_ow.town.actors[i]) - x * 16, Floor() - 16 - y * 16))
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
    OwPersona who = OwFolkPersona(a);
    return OwFolkDamage(&who);
  }
  return 0;
}

void OwFolkStep(void) {
  const OwTown *town = &g_ow.town;
  bool raid = town->count && RaidOn();
  for (int i = 0; i < town->count; i++) {
    const OwNpc *a = &town->actors[i];
    if (a->state == kNpcGone) continue;
    int x = NpcX(a), floor = Floor(), helper = 0, close = 1 << 20;
    for (int p = 0; p < Slots(); p++) {
      int d = PlayerNear(p, a, 400);
      if (d < close) close = d, helper = p;
    }
    if (close > 640) continue;  // Nothing happens to anyone unless a player is there to see it.
    OwPersona who = OwFolkPersona(a);
    int foe = kFoeNone, goal = 0, near = 1 << 20;
    for (int k = 0; k < kNormalSlots; k++) {
      const OwEnemyDef *def = OwEnemyBySprite(spr_spriteid[k]);
      int dx = (int16)GetSprXPos(k) - x, d = abs(dx), y = (int16)GetSprYPos(k);
      if (!spr_current_status[k] || !def || y >= floor + 8 || y <= floor - 56) continue;
      if (spr_current_status[k] != 8) {
        // OwEnemyHpStep clears the HP right after: seen here, the enemy went down just now. Whoever was near helped.
        OwFolk *f = spr_current_status[k] > 1 && g_ow.spr_hp[k] && d <= 72 && close <= 160 ? OwFolkFind(&g_ow.folks, town->left, i) : NULL;
        if (f && f->mode != kFolkCalm && OwFolkFirst(f, OwZonePlayer(helper), kDidSave, g_ow.clock)) {
          OwFolkEmote(f, kEmoteHeart);
          OwFolkWarm(f, OwZonePlayer(helper), 8);
        }
        continue;
      }
      if (d < 12 && y + 16 > floor - 26) Hurt(a, def->damage * Frail(), -1);
      if (Strikes(a, dx)) OwEnemyVillagerHit(k, OwFolkDamage(&who));
      if (d <= (who.fights && g_ow.raider[k].member ? 160 : 72) && d < near) foe = kFoeEnemy, near = d, goal = a->x + dx;
    }
    for (int p = 0; p < Slots() && !foe; p++) {
      int d = PlayerNear(p, a, 48);
      if (d <= 96 && d < near && Wanted(p)) foe = kFoePlayer, near = d, goal = a->x + (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) - x;
    }
    if (!foe && raid) foe = kFoeBell, near = UINT16_MAX, goal = a->x;
    if (!foe || (a->state == kNpcInside && !who.fights)) continue;
    OwFolk *f = OwFolkGet(&g_ow.folks, town->left, i);
    if (f) OwFolkAlarm(f, foe, goal, near);
  }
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
    if (f) OwFolkWarm(f, player, 10);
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
  OwTalkMood mood = {.who = OwFolkPersona(a), .level = OwFolkLevel(player, a), .keys = __builtin_popcount(g_ow.story.keys[player]),
                     .newcomer = a->graves && !OwFolkPoints(&g_ow.folks, left, a->home, player)};
  bool asleep = OwIsNight(clock) && !OwHasTrait(&mood.who, kTraitNightOwl);
  OwFolk *f = asleep ? NULL : OwFolkGet(&g_ow.folks, left, a->home);
  if (give && !asleep && OwInvSelectedItem(&g_ow.inv[slot])) {
    *talk = (OwTalk){a->id, Give(f, &mood.who, player, &g_ow.inv[slot]), 0};
    return;
  }
  if (f && f->wound && OwFolkHp(f, &mood.who, g_ow.clock) < OwFolkMaxHp(&mood.who) && OwWarned(&g_ow.folks, player, left, g_ow.clock)) {
    *talk = (OwTalk){a->id, kOwHurtLine, 0};
    return;
  }
  if (f && OwFolkFirst(f, player, kDidTalk, g_ow.clock)) {
    mood.news = g_ow.story.key_clock && g_ow.clock + 1 - g_ow.story.key_clock < kOwKeyTalkDays * kOwDayFrames;
    OwFolkWarm(f, player, OwHasTrait(&mood.who, kTraitCheerful) ? 3 : 2);
    mood.page = SmallGift(a, &mood.who, mood.level, &g_ow.inv[slot]) ? kPageGift : mood.level == kLevelBest ? kPageBest : mood.level == kLevelClose ? kPageClose : kPageNone;
  }
  int friend = OwFolkFriend(g_ow.seed, left, a->home, g_ow.town.count);
  if (friend >= 0 && g_ow.town.actors[friend].state == kNpcGone && mood.page != kPageGift) mood.page = kPageLost;
  OwTalkStart(&g_ow.dialogue, player, left, a, clock, &mood);
}

bool OwHomeOpen(int player) {
  return g_ow.claims.house[player] && !OwHostile(&g_ow.folks, player, g_ow.claims.left[player]);
}

bool OwBedOpen(int player) {
  if (!g_ow.beds.valid[player]) return false;
  int x = g_ow.beds.x[player];
  OwVillage v = g_ow.beds.y[player] > 200 ? OwOutpostAt(g_ow.seed, x) : OwVillageAt(g_ow.seed, x);
  return !v.count || !OwHostile(&g_ow.folks, player, v.left);
}
