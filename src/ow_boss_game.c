// Boss framework, the game side (ticket 084): players, Goombas, gates, sounds and drawing around ow_boss.c.
//
// A fight is shared state. The players of one room can be in two zones (they split at 224 px and Bramblebrow's room is
// 448 px wide), so the primary zone steps the fight once a frame, and each player's own context records where the player
// stands and takes and gives hits. Each zone spawns and counts its own Goombas.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "ow_boss.h"
#include "ow_boss_line.h"
#include "ow_side.h"
#include "ow_arena.h"
#include "ow_edit.h"
#include "ow_enemy.h"
#include "ow_fort.h"
#include "ow_fort_draw.h"
#include "ow_fort_game.h"
#include "ow_hud.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_rng.h"
#include "ow_spawn.h"
#include "ow_villager.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/ppu.h"

static int g_test_kind;
static OwArena g_test;  // The SMW_OW_BOSS=1 or SMW_OW_ARENA room, the same on every boot of the seed. gate_in == 0 && !height: none.

static bool Log(void) {
  static int enabled = -1;
  if (enabled < 0) enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

static OwBoss *FightOf(int player) {
  for (int i = 0; i < kOwBossSlots; i++)
    if (OwBossFighting(&g_ow.bosses[i]) && (OwBossAlive(&g_ow.bosses[i]) >> player & 1))
      return &g_ow.bosses[i];
  return NULL;
}

// Window pixels of the arena's left wall and floor.
static int OriginX(const OwBoss *b) { return (b->arena.x0 - g_ow.window_x0) * 16; }
static int OriginY(const OwBoss *b) { return (b->arena.floor - g_ow.window_y0) * 16; }

// A new fight would wipe what a rematch still owes someone.
static bool Free(const OwBoss *b) { return !b->kind && !b->spoils; }

bool OwBossStart(int kind, int stronghold, const OwArena *arena) {
  OwBoss *slot = NULL;
  for (int i = kOwBossSlots - 1; i >= 0; i--) {
    OwBoss *b = &g_ow.bosses[i];
    if (Free(b)) slot = b;
    else if (b->kind && b->arena.x0 == arena->x0 && b->arena.floor == arena->floor) return false;  // Already on.
  }
  if (!slot || kind <= kOwBossNone || kind >= kOwBossKinds || !kOwBossDefs[kind].hp || (kOwBossDefs[kind].level && !g_ow_zones))
    return false;
  OwBossBegin(slot, kind, stronghold, arena);
  slot->again = stronghold > 0 && stronghold != kOwCastle && OwStoryBossBeaten(stronghold);
  if (Log())
    printf("ow boss f%u countdown at %d,%d\n", g_ow.clock, arena->x0, arena->floor), fflush(stdout);
  return true;
}

int OwBossCamLower(void) {
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    int x = (int16)player_xpos + 8 - OriginX(b), feet = (int16)player_ypos + 32 - OriginY(b);
    if (b->kind == kOwBossCloudGuy && x >= 0 && x < OwBossWidth(b) && feet <= 0 && feet > -b->arena.height * 16) return 56;
  }
  return 0;
}

static void Gate(const OwArena *a, int x, bool shut) {
  for (int i = 1; i <= 2; i++)
    OwWriteCastleTile(x, a->floor - i, shut ? kMatCastleStone : kMatAir);
}

// ---- Reznor. The room is the castle's own: nobody is shut in, and the fight goes on as long as someone alive is there.

static OwBoss *Reznor(void) {
  for (int i = 0; i < kOwBossSlots; i++)
    if (g_ow.bosses[i].kind == kOwBossReznor) return &g_ow.bosses[i];
  return NULL;
}

static const OwFortPart *Guard(int *room) {
  for (*room = 1; *room <= OwFortDefAt(kFortCastle)->rooms; ++*room)
    if (OwFortGuardOf(kFortCastle, *room)) return OwFortGuardOf(kFortCastle, *room);
  return NULL;
}

static void WatchReznor(void) {
  int room;
  const OwFortPart *g = Guard(&room);
  OwBoss *b = Reznor();
  unsigned inside = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    const OwFortMan *m = &g_ow.forts.man[p];
    if (m->alive && m->fort == kFortCastle + 1 && m->room == room) inside |= 1 << p;
  }
  if (b) {
    int step = b->step;
    OwReznorStep(b, inside);
    if (Log() && (b->step != step || !b->kind))
      printf("ow reznor f%u %s, %d pairs gone, %d left, players %x\n", g_ow.clock, b->kind ? "bridge" : "over", b->step, b->hp, inside), fflush(stdout);
    return;
  }
  if (!g || !inside || g_ow.story.minis & kOwMiniReznor || OwFortDone(&g_ow.forts, kFortCastle, room)) return;
  for (int i = 0; i < kOwBossSlots && !b; i++)
    if (Free(&g_ow.bosses[i])) b = &g_ow.bosses[i];
  if (!b) return;
  const OwFortRoom *r = &OwFortDefAt(kFortCastle)->room[room - 1];
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, kFortCastle);
  int start = 0;
  for (int i = r->first; i < r->first + r->count; i++)
    if (OwFortDefAt(kFortCastle)->parts[i].kind == kFortStart) start = s->x + OwFortDefAt(kFortCastle)->parts[i].x;
  OwArena arena = {s->x + r->x, s->x + r->x + r->w - 1, start, start, start, start, start, s->y + g->c - 1, r->h - 3};
  OwReznorBegin(b, &arena, (g->x - r->x) * 16, (g->y - g->c + 1) * 16);
  if (Log())
    printf("ow reznor f%u starts, players %x\n", g_ow.clock, inside), fflush(stdout);
}

bool OwReznorHole(int sx, int sy) {
  const OwBoss *b = Reznor();
  if (!b || !b->step) return false;
  int room;
  const OwFortPart *g = Guard(&room);
  return g && sy == g->c - 1 && (sx < g->x ? g->x - 1 - sx : sx - g->x) < b->step;
}

static bool Holds(const OwBoss *b, int i) {
  return b->spots >> i & 1 ? false : b->state != kBossBeaten || b->timer < kReznorHolds;
}

void OwReznorRide(int slot) {
  const OwBoss *b = Reznor();
  uint16 *xpos = (uint16 *)SmwPlayerCtxByte(slot, &player_xpos), *ypos = (uint16 *)SmwPlayerCtxByte(slot, &player_ypos);
  if (!b || !(b->players >> OwZonePlayer(slot) & 1) || (int8)*SmwPlayerCtxByte(slot, &player_yspeed) < 0 || *SmwPlayerCtxByte(slot, &player_current_state)) return;
  int x = (int16)*xpos + 8 - OriginX(b), feet = (int16)*ypos + 32 - OriginY(b);
  for (int i = 0; i < kReznors; i++) {
    int px, top, was, old;
    OwReznorPlatform(b, i, 0, &px, &top);
    OwReznorPlatform(b, i, 1, &was, &old);
    if (!Holds(b, i) || abs(x - px) >= kReznorWide / 2 + 5 || feet < top - 3 || feet >= top + 8) continue;
    *ypos += top + 1 - feet, *xpos += px - was;
    *SmwPlayerCtxByte(slot, &player_yspeed) = 16;
    *SmwPlayerCtxByte(slot, &misc_player_on_solid_sprite) = 1;
    return;
  }
}

static void HitReznor(OwBoss *b, int player, int i) {
  if (!OwReznorHit(b, i)) return;
  io_sound_ch1 = 3;
  if (!b->hp) g_ow.story.minis |= kOwMiniReznor, io_sound_ch3 = 9;  // For everyone, and for good.
  if (Log())
    printf("ow reznor f%u p%d hits platform %d, %d left\n", g_ow.clock, player, i, b->hp), fflush(stdout);
}

static void MeetReznor(OwBoss *b, int player, int x, int feet) {
  if (player_current_state || b->state != kBossWalk || !(b->players >> player & 1)) return;
  int head = feet - (player_current_power_up && !player_ducking_flag ? 26 : 14);
  for (int i = 0; i < kReznors; i++) {
    int px, py;
    if (OwReznorBall(b, i, &px, &py) && !(b->shot[i].hit >> player & 1) && abs(px - x) < 10 && py > head - 4 && py < feet + 4) {
      b->shot[i].hit |= 1 << player;
      OwPlayerHurt(kOwBossDefs[kOwBossReznor].touch);
      if (player_current_state) return;
    }
    if (!(b->spots >> i & 1)) continue;
    OwReznorPlatform(b, i, 0, &px, &py);
    if (abs(px - x) < kReznorWide / 2 + 5 && (int8)player_yspeed < 0 && head >= py - 2 && head <= py + kReznorDeep) {
      player_yspeed = 16;
      io_sound_ch1 = 1;
      HitReznor(b, player, i);
    } else if (abs(px - x) < 17 && feet > py - kReznorHigh + 4 && head < py - 2) {
      OwPlayerHurt(kOwBossDefs[kOwBossReznor].touch);
      if (player_current_state) return;
    }
  }
}

// A blade or a hammer counts too, from under the platform.
static bool StrikeReznor(OwBoss *b, int player, uint8_t item, int x, int y, int w, int h) {
  int feet = (int16)player_ypos + 32 - OriginY(b);
  x -= OriginX(b), y -= OriginY(b);
  for (int i = 0; i < kReznors; i++) {
    int px, py;
    OwReznorPlatform(b, i, 0, &px, &py);
    if ((item != kOwItemHammer && OwItem(item)->tool.kind != kToolMelee) || !(b->spots >> i & 1) || feet <= py + kReznorDeep || x >= px + kReznorWide / 2 || x + w <= px - kReznorWide / 2 || y >= py + kReznorDeep || y + h <= py)
      continue;
    HitReznor(b, player, i);
    return true;
  }
  return false;
}

// ---- Optional surface fights. Each runs once per world tick, even across zones.

static OwBoss *SideBoss(int number) {
  for (int i = 0; i < kOwBossSlots; i++)
    if (g_ow.bosses[i].kind && g_ow.bosses[i].stronghold == number) return &g_ow.bosses[i];
  return NULL;
}

static void WatchSideBoss(int f) {
  const OwFortDef *d = OwFortDefAt(f);
  int room = d->rooms - 1;  // The last is the vault (build.py).
  OwBoss *b = SideBoss(d->number);
  unsigned inside = 0;
  for (int p = 0; p < kOwPlayers; p++) {
    const OwFortMan *m = &g_ow.forts.man[p];
    if (m->alive && m->fort == f + 1 && m->room == room) inside |= 1 << p;
  }
  if (b) {
    if (OwBossSide(b)) {
      // Count arrivals together until the first blow or the end of the opening walk.
      if (b->state == kBossWalk && !b->attacks && b->hp == b->hp_max) {
        b->spots |= inside;
        int n = 0;
        for (int p = 0; p < kOwPlayers; p++) n += b->spots >> p & 1;
        b->hp = b->hp_max = OwBossHp(kOwBossDefs[b->kind].hp, n);
      }
      b->players = inside;
      int state = b->state;
      OwBossStep(b);
      if (Log() && (state != b->state || !b->kind))
        printf("ow side boss %d f%u %s hp %d players %x\n", d->number, g_ow.clock, b->kind ? kOwBossDefs[b->kind].states[b->state].name : "reset", b->hp, inside), fflush(stdout);
      return;
    }
    int hp = b->hp;
    OwBigBooStep(b, inside);
    if (hp && !b->hp) g_ow.story.minis |= kOwMiniBigBoo << (d->number - kOwHouse);  // For everyone, and for good.
    if (Log() && (b->hp != hp || !b->kind))
      printf("ow bigboo f%u house %d %s, %d left, players %x, came %d times\n", g_ow.clock, d->number - kOwHouse + 1, b->kind ? "hit" : "over", b->hp, inside, b->attacks), fflush(stdout);
    return;
  }
  if (!inside || OwStoryBossBeaten(d->number)) return;
  for (int i = 0; i < kOwBossSlots && !b; i++)
    if (Free(&g_ow.bosses[i])) b = &g_ow.bosses[i];
  if (!b) return;
  const OwFortRoom *r = &d->room[room - 1], *before = r - 1;
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  int lantern = 0;
  for (int i = before->first; i < before->first + before->count; i++)
    if (d->parts[i].kind == kFortLantern) lantern = s->x + d->parts[i].x;
  OwArena arena = {s->x + r->x, s->x + r->x + r->w - 1, lantern, lantern, lantern, lantern, lantern, s->y + r->y + r->h - 1, r->h - 1};
  if (OwIsSide(d->number)) {
    int count = 0;
    for (int p = 0; p < kOwPlayers; p++)
      if (inside >> p & 1) count++;
    OwBossBegin(b, kOwBossCaptain + d->number - kOwLookout, d->number, &arena);
    b->state = kBossWalk, b->players = b->spots = inside;
    b->hp = b->hp_max = OwBossHp(kOwBossDefs[b->kind].hp, count);
    b->body[0] = (OwBossBody){.x = OwBossWidth(b) * 8, .dir = 1, .alive = 1};
    if (b->kind == kOwBossCloudGuy) OwCloudGuyBegin(b);
    if (Log()) printf("ow side boss %d f%u starts hp %d players %x\n", d->number, g_ow.clock, b->hp, inside), fflush(stdout);
    return;
  }
  OwBigBooBegin(b, &arena, d->number);
  if (Log())
    printf("ow bigboo f%u house %d starts, players %x\n", g_ow.clock, d->number - kOwHouse + 1, inside), fflush(stdout);
}

static void MeetBigBoo(OwBoss *b, int slot, int player, int x, int feet) {
  b->spots = (b->spots & ~(1 << player)) | OwWears(&g_ow.inv[slot], kOwItemGhostLamp) << player;
  if (player_current_state || !(b->players >> player & 1) || b->state == kBossBeaten) return;
  // The buttons of the original: run held picks a block up and carries it, letting go throws it, up or down with the pad.
  bool run = io_controller_hold1 & 0x40;
  int held = OwBigBooHeld(b, player);
  if (held < 0 && run && !player_riding_yoshi_flag && !player_carrying_something_flag1 && OwBigBooTake(b, player, x, feet)) {
    held = OwBigBooHeld(b, player);
    timer_display_player_pick_up_pose = 8;
  }
  if (held >= 0) {
    b->shot[held].x = (x + (player_facing_direction ? 11 : -11)) * 16, b->spot[held] = (feet - (player_current_power_up ? 7 : 1)) * 16;
    if (!run || player_riding_yoshi_flag) {
      OwBigBooThrow(b, player, player_facing_direction ? 1 : -1, (int8)player_xspeed, io_controller_hold1 & 8 ? -1 : io_controller_hold1 & 4 ? 1 : 0);
      io_sound_ch1 = 3;
      timer_display_player_kicking_pose = 12;
      if (Log())
        printf("ow bigboo f%u p%d throws block %d, vx %d vy %d from %d, he is at %d,%d in step %d\n", g_ow.clock, player, held, b->shot[held].vx, (int8)b->shot[held].pad, x, b->body[0].x >> 4, b->body[0].y >> 4, b->step), fflush(stdout);
    }
  }
  if (OwBigBooShown(b) < kBooSolid || b->step != kBooOut || b->state != kBossWalk) return;
  int head = feet - (player_current_power_up && !player_ducking_flag ? 26 : 14), mid = (head + feet) / 2, tall = (feet - head) / 2;
  int dx = abs(x - (b->body[0].x >> 4)), dy = abs(mid - (b->body[0].y >> 4)) - tall;
  if (dy < 0) dy = 0;
  if (dx * dx + dy * dy < 26 * 26) OwPlayerHurt(b->stronghold >= kOwHouse + 2 ? kOwBossDefs[kOwBossBigBoo].heavy : kOwBossDefs[kOwBossBigBoo].touch);
  for (int i = 0; i < OwBigBooRing(b) && !player_current_state; i++) {
    int bx, by;
    OwBigBooRinger(b, i, &bx, &by);
    if (abs(bx - x) < 11 && by > head - 5 && by < feet + 5) OwPlayerHurt(OwContactDamage(0x37));
  }
}

static void StepFight(OwBoss *b) {
  int state = b->state, hp = b->hp, ending = OwBossEnding(b), alive = OwBossAlive(b);
  if (Log() && b->frost == kBossFrostWait)
    printf("ow boss f%u %s slowed by frost\n", g_ow.clock, kOwBossDefs[b->kind].name), fflush(stdout);
  b->minions = b->minion_count;
  b->minion_count = 0;
  OwBossStep(b);
  if (ending && !alive) b->kind = kOwBossNone;  // All have skipped it.
  for (int p = 0; p < kOwPlayers && ending && !b->kind; p++)
    if (alive >> p & 1) g_ow.story.home_at[p] = g_ow.clock + 1;
  if (state >= kBossWipe && !b->kind) Gate(&b->arena, b->arena.gate_in, false);
  if (b->again && state >= kBossWipe && !b->kind) Gate(&b->arena, b->arena.gate_out, false);  // His vault was open before.
  // Not on frame 0: the first player's pad is read a frame late, and the stone would crush them in the gateway.
  if (b->kind && b->state == kBossIntro && b->timer == 4) {
    Gate(&b->arena, b->arena.gate_in, true);
    if (b->again) Gate(&b->arena, b->arena.gate_out, true);
  }
  if (b->state == kBossBeaten && b->timer == kBossExitFrame) {
    Gate(&b->arena, b->arena.gate_in, false);
    Gate(&b->arena, b->arena.gate_out, false);
  }
  if (Log() && (b->state != state || !b->kind))
    printf("ow boss f%u %s phase %d hp %d/%d attacks %d x %d target p%d alive %x\n", g_ow.clock,
           b->kind ? kOwBossDefs[b->kind].states[b->state].name : "over", b->phase + 1, hp, b->hp_max, b->attacks,
           b->body[0].x >> 4, b->target, OwBossAlive(b)), fflush(stdout);
}

static bool SlotNear(const OwBoss *b, int slot) {
  int p = OwZonePlayer(slot);
  return b->away[p] < kBossGoneFrames && b->px[p] > -20 * 16 && b->px[p] < OwBossWidth(b) + 20 * 16 && abs(b->py[p]) < 224;
}

static bool ZoneNear(const OwBoss *b) {
  for (int s = 0; s < OwZoneSlots(); s++)
    if (SlotNear(b, s)) return true;
  return false;
}

static void SpawnMinion(const OwBoss *b, int x) {
  int k = FindFreeNormalSpriteSlot_LowPriority();
  if (k & 0x80) return;
  SetSprXYPos(k, OriginX(b) + x - 8, OriginY(b) - b->arena.height * 16);
  spr_current_status[k] = 1;
  spr_spriteid[k] = kOwSprGoomba;
  InitializeNormalSpriteRAMTables(k);
  spr_load_status_table_index[k] = 0xff;
  spr_property_bits167a[k] |= 4;  // The arena is wider than the camera.
  g_ow.spawns++;
}

// Goombas belong to the zone of the player nearest to where they land.
static void ZoneMinions(OwBoss *b) {
  if (b->state == kBossCall && b->timer == 1 && !OwBossHolds(b))
    for (int i = 0; i < b->spots; i++) {
      int near = -1;
      for (int p = 0; p < kOwPlayers; p++)
        if ((OwBossAlive(b) >> p & 1) && (near < 0 || abs(b->px[p] - b->spot[i]) < abs(b->px[near] - b->spot[i])))
          near = p;
      for (int s = 0; s < OwZoneSlots(); s++)
        if (OwZonePlayer(s) == near) SpawnMinion(b, b->spot[i]);
    }
  bool vanish = b->state == kBossWipe || b->state == kBossBeaten;
  for (int k = 0; k < 12; k++) {
    int x = (int16)GetSprXPos(k) + 8 - OriginX(b), y = (int16)GetSprYPos(k) - OriginY(b);
    if (!spr_current_status[k] || spr_spriteid[k] != kOwSprGoomba || x < 0 || x >= OwBossWidth(b) || y > 0 || y < -b->arena.height * 16 - 16)
      continue;
    if (spr_current_status[k] != 2 && spr_current_status[k] != 4) b->minion_count++;
    if (vanish && spr_current_status[k] >= 8) SprStatus02_Dead_SetNorSprStatus04(k);
  }
}

// A rematch pays everyone who was in the fight, in their own zone. A full bag loses nothing: while the arena
// is up, a player with no room for everything keeps his bit in b->spoils; once he is out of the arena, OwGive
// pays him through and the rest lies at his feet in a satchel.
static void PaySpoils(OwBoss *b) {
  bool bowser = b->stronghold == kOwBowser;
  for (int s = 0; s < (g_simultaneous_coop ? OwZoneSlots() : 1); s++) {
    int player = OwZonePlayer(s), tier = bowser ? 8 : OwBossTier(b->stronghold), bar = bowser ? 71 : 31 + tier;  // Nova; or copper, iron, silver, gold.
    if (!(b->spoils >> player & 1)) continue;
    int n = 3 + OwHash3(g_ow.seed + b->stronghold, g_ow.story.won_day[b->stronghold % kOwBowser], player) % 3;  // The day may have changed since the win.
    if (g_ow.arena) {
      OwInv v = g_ow.inv[s];  // Room for everything? Tried on a copy, as TakeReward does.
      int got = 0;
      for (int k = 0; k < n; k++) got += OwInvAdd(&v, bar);
      for (int k = 0; bowser && k < 3; k++) got += OwInvAdd(&v, 14);
      if (got < n + (bowser ? 3 : 0)) continue;  // No room: his bit stays until he is out of the arena.
      g_ow.inv[s] = v;
    } else {
      OwGive(s, bar, n);  // Out of the arena: what does not fit lies at his feet in a satchel.
      if (bowser) OwGive(s, 14, 3);
    }
    b->spoils &= ~(1 << player);
    g_ow.coins[s] += 25 * tier;
    OwHudSpoils(player, n, bar, bowser ? 3 : 0, 25 * tier);
    if (Log())
      printf("ow boss f%u p%d spoils: %d of item %d, %d gems, %d coins\n", g_ow.clock, player, n, bar, bowser ? 3 : 0, 25 * tier), fflush(stdout);
  }
}

void OwBossGameStep(void) {
  // Offline, Start stops the fight too.
  if (flag_pause && !g_simultaneous_coop) return;
  if (OwPrimaryZone()) {
    WatchReznor();
    for (int f = kFortHouse; f < OwFortCount(); f++) WatchSideBoss(f);
  }
  for (int i = 0; i < kOwBossSlots; i++) {
    OwBoss *b = &g_ow.bosses[i];
    if (b->spoils) PaySpoils(b);  // A rematch's spoils: paid in the arena, and once it is down, by OwGive even on a freed slot.
    if (!b->kind) continue;
    if (b->kind == kOwBossReznor) {
      if (b->events && ZoneNear(b)) *(b->events & kBossEvThud ? &io_sound_ch3 : &io_sound_ch1) = b->events & kBossEvThud ? 7 : 16;
      continue;
    }
    if (b->kind == kOwBossBigBoo || OwBossSide(b)) {
      if (!b->events || !ZoneNear(b)) continue;
      if (b->events & kBossEvGrowl) io_sound_ch1 = b->hp ? 40 : 35;
      else if (b->events & kBossEvScrape) io_sound_ch1 = 16;
      if (b->events & kBossEvThud) io_sound_ch3 = b->kind == kOwBossCloudGuy ? 24 : 7;  // Thunder.
      continue;
    }
    if (OwPrimaryZone()) StepFight(b);
    if (flag_pause)
      for (int s = 0; s < OwZoneSlots(); s++) b->away[OwZonePlayer(s)] = 0;
    if (!b->kind || !ZoneNear(b)) continue;
    if (!kOwBossDefs[b->kind].level) ZoneMinions(b);
    if (b->events & kBossEvShake) timer_shake_layer1 = 24;
    if (b->events & kBossEvThud) io_sound_ch3 = 9;
    if (b->events & kBossEvGrowl) io_sound_ch1 = 37;
    if (b->events & kBossEvScrape) io_sound_ch1 = 1;
    if (b->state == kBossCountdown && b->timer % 60 == 1) io_sound_ch3 = 35;
  }
}

// ---- Players. Each function runs with that player's context loaded.

static void Place(const OwBoss *b, int col) {
  player_xpos = player_current_xpos = (col - g_ow.window_x0) * 16;
  player_ypos = player_current_ypos = OriginY(b) - 32;
  player_xspeed = player_yspeed = 0;
  mirror_current_layer1_xpos = misc_layer1_pos[0].x = player_xpos > 128 ? player_xpos - 128 : 0;
  mirror_current_layer1_ypos = misc_layer1_pos[0].y = player_ypos > 112 ? player_ypos - 112 : 0;
  InitializeLevelLayer1And2Tilemaps();
}

bool OwBossInput(int slot) {
  int player = OwZonePlayer(slot);
  if (g_test.height && (g_ow.acts[slot].press & kOwActPlace) && !player_current_state) {  // Use at the test room's gate.
    int x = g_ow.window_x0 * 16 + (int16)player_xpos + 8, y = g_ow.window_y0 * 16 + (int16)player_ypos + 32;
    if (abs(x - (g_test.gate_in * 16 + 8)) < 40 && x < g_test.gate_in * 16 + 8 && abs(y - g_test.floor * 16) < 8 &&
        OwBossStart(g_test_kind, g_test_kind, &g_test))
      return true;
  }
  OwBoss *b = FightOf(player);
  if (b && b->kind == kOwBossBigBoo && OwBigBooHeld(b, player) >= 0) player_carrying_something_flag2 = 1;  // His hands are full: a sprite is not picked up, too.
  if (b && OwBossOpenRoom(b)) return false;
  if (b && OwBossEnding(b)) {  // Nobody waits for anyone: whoever skips goes home alone.
    b->quit[player] = (io_controller_hold1 | io_controller_hold2) & 0x80 ? b->quit[player] + 1 : 0;
    if (b->quit[player] >= kEndSkip) b->players &= ~(1 << player);
    return true;
  }
  if (b && kOwBossDefs[b->kind].level) {  // shortcut: the button that opens the menu, held, stands for its "go home"; move it there when there is one.
    b->quit[player] = RtlOwPad(slot)->act & kOwActInv && b->state != kBossBeaten ? b->quit[player] + 1 : 0;
    if (b->quit[player] >= kBossQuitFrames) b->players &= ~(1 << player);
  }
  if (g_ow.arena && timer_stun_player) return true;  // Shaken: no tools either.
  if (!b || b->state != kBossIntro || b->timer >= kBossFreezeFrames) return false;
  if (kOwBossDefs[b->kind].level) return true;
  int x = (int16)player_xpos + 8 - OriginX(b);
  if (x < 0 || x >= OwBossWidth(b))
    Place(b, b->arena.gate_in < b->arena.x0 ? b->arena.x0 + 4 + player : b->arena.x1 - 4 - player);
  return true;
}

bool OwBossShield(int slot) {
  const OwBoss *b = FightOf(OwZonePlayer(slot));
  uint32_t home = g_ow.story.home_at[OwZonePlayer(slot)];
  return (b && (b->state == kBossIntro || b->state == kBossBeaten)) || (home && g_ow.clock + 1 - home < kEndPage * kEndPages);  // Reading.
}

// On this very frame: nothing that happens later can take the key away. A rematch gives no key, only its spoils.
static void Won(OwBoss *b, int player) {
  if (!b->again) {
    OwStoryGiveKey(player, b->stronghold);
    return;
  }
  b->spoils = b->players;
  g_ow.story.won_day[b->stronghold % kOwBowser] = OwStoryToday(g_ow.clock);
}

static int Hit(OwBoss *b, int player, int body, int damage, bool bomb) {
  int before = b->hp, state = b->state;
  if (!OwBossHit(b, player, body, damage, bomb)) return 0;
  io_sound_ch3 = 40;
  if (!b->hp && OwBossSide(b)) g_ow.story.minis |= OwStorySide(b->stronghold, kOwMiniCaptain);
  else if (!b->hp) Won(b, player);
  if (!b->hp && b->stronghold == 7 && !b->again)
    for (int s = 0; s < OwZoneSlots(); s++)
      if (OwZonePlayer(s) == player) OwInvAdd(&g_ow.inv[s], 124);
  if (Log())
    printf("ow boss f%u hit by p%d in %s: hp %d -> %d%s\n", g_ow.clock, player, kOwBossDefs[b->kind].states[state].name,
           before, b->hp, b->hp || OwBossSide(b) || (b->kind == kOwBossBowser && !b->again) ? "" : b->again ? ", beaten again" : ", key given"), fflush(stdout);
  return before - b->hp;
}

int OwBossRoomHit(OwBoss *b, int player, int damage, bool bomb) { return Hit(b, player, 0, damage, bomb); }

void OwBossRoomWon(OwBoss *b, int player) {
  if (b->state == kBossBeaten) return;
  b->hp = 0;
  Won(b, player);
  b->state = kBossBeaten;
  b->timer = 0;
}

void OwBossRoomOver(OwBoss *b, int player) {
  if (!b->kind) return;
  OwBossRoomWon(b, player);
  int left = kOwBossDefs[b->kind].states[kBossBeaten].frames[0] - kBossRoomEndFrames;
  if (b->timer < left) b->timer = left;
}

void OwBossPlayer(int slot) {
  int player = OwZonePlayer(slot);
  for (int i = 0; i < kOwBossSlots; i++) {
    OwBoss *b = &g_ow.bosses[i];
    if (!b->kind) continue;
    if (g_ow.arena) {  // Seen, and still at the gate for the others.
      if (g_ow.arena == i + 1) b->away[player] = 0;
      continue;
    }
    bool in = !kOwBossDefs[b->kind].level && OwBossAlive(b) >> player & 1;
    int x = (int16)player_xpos + 8 - OriginX(b), y = (int16)player_ypos + 32 - OriginY(b);
    b->px[player] = x, b->py[player] = y, b->away[player] = 0;
    if (b->kind == kOwBossReznor) {
      MeetReznor(b, player, x, y);
      continue;
    }
    if (b->kind == kOwBossBigBoo) {
      MeetBigBoo(b, slot, player, x, y);
      continue;
    }
    if (!in || !OwBossFighting(b) || (OwBossFlags(b, 0) & kBossSafe) || player_current_state) continue;
    int head = y - (player_current_power_up && !player_ducking_flag ? 26 : 14);
    const OwBossDef *def = &kOwBossDefs[b->kind];
    if (b->kind == kOwBossSwarm) {
      if (b->state != kBossDizzy && OwSwarmTouches(b, x - 5, head, 10, y - head))
        OwPlayerHurt(b->state == kBossCharge ? def->heavy : def->touch);
      continue;
    }
    if (b->kind == kOwBossCloudGuy) {
      OwSideMeet(b, player, x, y);
      if (!(OwBossAlive(b) >> player & 1)) return;
    }
    for (int j = 0; j < kOwBossShots && b->kind != kOwBossCloudGuy; j++) {
      OwBossShot *s = &b->shot[j];
      if (b->kind == kOwBossCaptain) {
        if (!s->life || abs(x - s->x) >= 12 || y <= -22 || b->calm[player]) continue;
        if ((int8)player_yspeed > 0 && y <= -8) {
          s->life = 0;
          BoostMarioSpeed();
        } else {
          OwPlayerHurt(4);
          if (!(OwBossAlive(b) >> player & 1)) return;
        }
        continue;
      }
      if (!s->life || (s->hit >> player & 1) || abs(s->x - x) >= 12 || y <= -10) continue;
      s->hit |= 1 << player;
      OwPlayerHurt(def->touch);
      if (!(OwBossAlive(b) >> player & 1)) return;  // Dead, and already back at the lantern.
    }
    for (int j = 0; j < 2; j++) {
      int x0, y0, x1, y1;
      if (!b->body[j].alive || b->calm[player] || !b->hp) continue;
      OwBossBox(b, j, &x0, &y0, &x1, &y1);
      if (x + 5 <= x0 || x - 5 >= x1 || y <= y0 || head >= y1) continue;
      if (player_in_air_flag && (int8)player_yspeed > 0 && y <= y0 + 16) {
        bool open = OwBossFlags(b, j) & kBossOpen;
        if (b->kind != kOwBossCaptain || b->state != kBossCharge)
          Hit(b, player, j, 2 * OwStompDamage(), false);  // BALANCE: doubled for bosses.
        b->calm[player] = 12;
        io_sound_ch1 = 2;
        BoostMarioSpeed();
        if (!open) player_xspeed = x < (x0 + x1) / 2 ? -32 : 32;  // His thorns throw the player off.
      } else if (!player_in_air_flag || (int8)player_yspeed >= 0 || y > y0 + 16) {  // Rising past his head is no touch.
        if (OwBossSide(b) && b->state == kBossDizzy) continue;
        OwPlayerHurt(OwBossFlags(b, j) & kBossHeavy ? def->heavy : def->touch);
        if (!(OwBossAlive(b) >> player & 1)) return;
      }
    }
  }
}

// BALANCE 4.4. shortcut: the tool table still has the smaller numbers for small enemies; use one table when it is retuned.
static int ToolDamage(uint8_t item) {
  switch (item) {
  case kOwItemCopperSword: return 2;
  case kOwItemCopperSword + 1: return 3;
  case kOwItemCopperSword + 2: return 4;
  case kOwItemCopperSword + 3: return 6;
  case 72: return 8;  // Nova sword.
  case kOwItemHammer: return 5;
  case kOwItemBoomerang: return 2;
  case kOwItemBomb: return 10;
  case kOwItemCape: return 3;
  case kOwItemFlower: return 2;
  case kOwItemIceFlower: return 1;
  case kOwItemSlingshot: return 1;
  default: return 0;
  }
}

bool OwBossToolHit(int slot, uint8_t item, int x, int y, int w, int h) {
  int player = OwZonePlayer(slot);
  OwBoss *b = FightOf(player);
  if (!b || (OwBossFlags(b, 0) & kBossSafe)) return false;
  if (b->kind == kOwBossReznor) return StrikeReznor(b, player, item, x, y, w, h);
  if (b->kind == kOwBossBigBoo) return false;  // It goes through him.
  if (g_ow.arena) return OwArenaToolHit(slot, item, ToolDamage(item), x, y, w, h);
  x -= OriginX(b), y -= OriginY(b);
  bool touched = false;
  if (b->kind == kOwBossSwarm) {
    if (!OwSwarmTouches(b, x, y, w, h)) return false;
    if (item == kOwItemIceFlower || item == kOwItemFrostBomb) OwBossFrost(b);
    Hit(b, player, 0, ToolDamage(item), item == kOwItemBomb);
    return true;
  }
  if (b->kind == kOwBossCaptain && ToolDamage(item)) {
    for (int i = 0; i < 2; i++) {
      OwBossShot *s = &b->shot[i];
      if (s->life && x < s->x + 8 && x + w > s->x - 8 && y < 0 && y + h > -22)
        s->life = 0, touched = true;
    }
  }
  if (b->kind == kOwBossCloudGuy && ToolDamage(item)) touched = OwSideToolHit(b, x, y, w, h);
  for (int j = 0; j < 2 && !(touched && !b->hp); j++) {
    int x0, y0, x1, y1;
    if (!b->body[j].alive) continue;
    OwBossBox(b, j, &x0, &y0, &x1, &y1);
    if (x >= x1 || x + w <= x0 || y >= y1 || y + h <= y0) continue;
    touched = true;
    if (item == kOwItemIceFlower || item == kOwItemFrostBomb) OwBossFrost(b);
    if (b->kind == kOwBossCaptain) {
      // The returning boomerang can approach from the side opposite its owner.
      int from = OwItem(item)->tool.kind == kToolMelee ? (int16)player_xpos + 8 - OriginX(b) : x + w / 2;
      bool behind = (from - (b->body[0].x >> 4)) * b->body[0].dir < 0;
      if (b->state == kBossCharge || (b->state == kBossWalk && !behind && y + h / 2 > y0 + 5)) continue;
      if (Hit(b, player, j, ToolDamage(item), item == kOwItemBomb) && behind && b->state == kBossCall)
        b->state = kBossWalk, b->timer = 0;
    } else Hit(b, player, j, ToolDamage(item), item == kOwItemBomb);
  }
  return touched;
}

// Returns a dead fighter to the lantern, where it waits for the end of the fight.
bool OwBossRespawn(int slot) {
  int player = OwZonePlayer(slot);
  OwBoss *b = FightOf(player);
  if (b && OwBossSide(b) && b->hp) {
    b->players &= ~(1 << player);
    if (!b->players) b->kind = kOwBossNone;
    return false;
  }
  if (!b || OwBossOpenRoom(b)) return false;  // Back to the lantern, and free to come again.
  b->dead |= 1 << player;
  if (g_ow.arena) {  // ow_zones.c takes the player out after this frame.
    OwHpFill(&g_ow.hp[slot]);
    OwCarryLost(slot);
    player_xspeed = player_yspeed = player_current_state = 0;
    timer_player_hurt = 127;
    if (Log())
      printf("ow boss f%u p%d falls in the arena\n", g_ow.clock, player), fflush(stdout);
    return true;
  }
  int col = b->arena.lantern - g_ow.window_x0, row = b->arena.floor - g_ow.window_y0;
  if ((unsigned)col >= kOwWindowW || (unsigned)row >= kOwWindowH) return false;
  Place(b, b->arena.lantern);
  OwHpFill(&g_ow.hp[slot]);
  player_current_state = 0;
  timer_player_hurt = 127;
  if (Log())
    printf("ow boss f%u p%d back at the lantern\n", g_ow.clock, player), fflush(stdout);
  return true;
}

bool OwBossQuiet(void) {
  for (int i = 0; i < kOwBossSlots; i++)
    if (g_ow.bosses[i].kind && ZoneNear(&g_ow.bosses[i])) return true;
  return false;
}

// ---- Saving. The world is saved as if the fight had been lost.

bool OwBossGateTile(int i, int *x, int *y) {
  for (int j = 0; j < kOwBossSlots; j++) {
    const OwBoss *b = &g_ow.bosses[j];
    int n = !b->kind || OwBossOpenRoom(b) || b->state == kBossCountdown ? 0 : b->state == kBossBeaten || b->again ? 4 : 2;
    if (i >= n) {
      i -= n;
      continue;
    }
    *x = i < 2 ? b->arena.gate_in : b->arena.gate_out, *y = b->arena.floor - 1 - (i & 1);
    return true;
  }
  return false;
}

bool OwBossSavedPlace(int player, int *x, int *y) {
  const OwBoss *b = FightOf(player);
  if (!b || (b->stronghold == kOwBowser && b->state == kBossBeaten && !b->again)) return false;  // They are saved where the ending sets them down: OwArenaHome.
  int floor = b->arena.floor;
  if (OwBossSide(b)) {  // The wreck's lantern stands above the water, not on the bottom of the hold.
    int f = kFortLookout + b->stronghold - kOwLookout;
    const OwFortDef *d = OwFortDefAt(f);
    const OwFortRoom *r = &d->room[d->rooms - 3];
    for (int i = r->first; i < r->first + r->count; i++)
      if (d->parts[i].kind == kFortLantern) floor = OwFortSiteAt(g_ow.seed, f)->y + d->parts[i].y + 1;
  }
  *x = b->arena.lantern * 16, *y = floor * 16 - 32;
  return true;
}

// ---- The test room.

void OwBossTestRoom(int kind, const OwArena *arena) { g_test_kind = kind, g_test = *arena; }
const OwArena *OwBossTestArena(void) { return &g_test; }

bool OwBossTestSpawn(uint16_t *x, uint16_t *y) {
  if (!g_test.height) return false;
  *x = (g_test.lantern - g_ow.window_x0) * 16, *y = (g_test.floor - g_ow.window_y0) * 16 - 32;
  return true;
}

const OwBoss *OwBossShown(int player) {
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    if (b->kind && b->away[player] < 3 && b->px[player] > -20 * 16 && b->px[player] < OwBossWidth(b) + 64 && abs(b->py[player]) < 224)
      return b;
  }
  return NULL;
}

// ---- Drawing: an overlay like the villagers, never part of the state. Bramblebrow is the player's own Goomba, read from
// video memory as he is drawn and scaled up. Everything else here is original art.

static uint32_t ArtColor(char c) {
  switch (c) {
  case '#': return 0x1c1420;
  case 'g': return 0x3f8a34;
  case 'G': return 0x86cc4a;
  case 'r': return 0xd8304c;
  case 'w': return 0xfff4d8;
  case 'y': return 0xe8c078;
  case 'o': return 0xa8713c;
  case 'b': return 0x6a4024;
  case 'Y': return 0xffd83c;
  default: return 0;
  }
}

// One line of a picture made of strings, top left at x, y.
static void Art(const Line *l, int x, int y, const char *const *rows, int w, int h, int scale, bool flip) {
  int row = l->y - y;
  if (row < 0 || row >= h * scale) return;
  const char *s = rows[row / scale];
  for (int i = 0; i < w * scale; i++) {
    char c = s[flip ? w - 1 - i / scale : i / scale];
    if (c != '.') Dot(l, x + i, ArtColor(c));
  }
}

// Gold chevrons move away from the attacker during the windup.
void OwBossRushLine(const Line *l, int x, int y, int dir, int timer) {
  static const char *const arrow[] = {
    "###....", "#ww#...", ".#wY#..", "..#wY#.", "...#YY#",
    "..#YY#.", ".#Yr#..", "#Yr#...", "###....",
  };
  for (int i = 0; i < 2; i++)
    Art(l, x + dir * (5 + 9 * i + timer / 3 % 5) - 3, y - 4, arrow, 7, 9, 1, dir < 0);
}

static void HallWarningLine(const Line *l, int cam) {
  static const char *const down[] = {
    "###.....###", "#ww#...#wY#", "#wYY#.#YYr#", ".#wYY#YYr#.",
    "..#wYYYr#..", "...#YYr#...", "....#r#....", ".....#.....",
  };
  int x, y;
  if (!OwArenaHallWarning(&x, &y)) return;
  if (OwArenaScrolls()) {  // Ludwig winds up in his shell.
    static const char *const arc[] = {
      ".....#####", "...##wwYY#", "..#wYY###.", ".#wY##....", "#wY#......",
      "#Y#.......", "#r#.......", ".#........",
    };
    int lift = g_ow.clock / 3 & 3;
    Art(l, x - cam - 20, y - 10 + lift, arc, 10, 8, 1, false);
    Art(l, x - cam + 10, y - 7 - lift, arc, 10, 8, 1, true);
    return;
  }
  for (int i = 0; i < 2; i++)
    Art(l, x - cam - 5, y + 18 + 10 * i + (g_ow.clock / 3 & 3), down, 11, 8, 1, false);
}

static const char *const kCrownUp[] = {
  "..#.....#....#..", ".#G#...#G#..#G#.", ".#gG#.#gG#.#gG#.", "#.#gG#gGG#gGg#.#", "G##rgGgr#gGrg##G", "#gGg##gGg##gGgg#", ".##..##..##..##.",
};
static const char *const kCrownDown[] = {
  "................", "................", "...####..####...", ".##gGg###gGgg##.", "#gG##rgGgr##gGg#", "#g#.##gg###..#G#", "#G#...##.....#g#",
};
static const char *const kWave[] = {
  "......####......", "....##wwww##....", "...#wwyyyyww#...", "..#wyyyyyyyyw#..", "..#yyoo####oyw#.", ".#wyoo#....#oy#.",
  ".#yyo#......##..", "#wyoo#..........", "#yyooo##........", "#yooooo###......", "#ooooooooo####..", "################",
};
static const char *const kPuff[] = {"..###...", ".#wwy##.", "#wwyyoy#", "#yyooyo#", ".######."};
static const char *const kChip[] = {"##..", "#o##", ".#b#", "..##"};
static const char *const kStar[] = {"..#..", ".#Y#.", "#YwY#", ".#Y#.", "..#.."};
static const char *const kKey[] = {
  "..####..", ".#YYYY#.", "#Yg##gY#", "#Y#..#Y#", "#Yg##gY#", ".#YYYY#.", "..#YY#..", "...#Y#..", "...#Y##.", "...#YYY#", "...#Y##.", "...#YYY#", "...#YG#.", "....##..",
};

static uint32_t SpriteRgb(Ppu *ppu, int tile, int palette, int x, int y) {
  tile += (x >> 3) + (y >> 3) * 16;
  const uint16_t *t = &ppu->vram[(PPU_objTileAdr1(ppu) + tile * 16 + (y & 7)) & 0x7fff];
  const uint16_t *hi = &ppu->vram[(PPU_objTileAdr1(ppu) + tile * 16 + 8 + (y & 7)) & 0x7fff];
  int s = 7 - (x & 7);
  int c = (*t >> s & 1) | (*t >> (s + 8) & 1) << 1 | (*hi >> s & 1) << 2 | (*hi >> (s + 8) & 1) << 3;
  if (!c) return 0;
  uint32_t v = ppu->cgram[palette + c];
  return 1u << 24 | (v & 31) << 19 | (v >> 5 & 31) << 11 | (v >> 10 & 31) << 3;
}

static uint32_t GoombaRgb(Ppu *ppu, int frame, int x, int y, bool closed) {
  if (closed && y >= 6 && y <= 8 && x >= 2 && x <= 8 && x != 5) {  // Shut lids: the cap's color and a line.
    if (y == 7) return 1u << 24 | ArtColor('#');
    x = 11, y = 8;
  }
  return SpriteRgb(ppu, 0xa8 + 2 * frame, 0xa0, x, y);
}

static void DrawBody(const Line *l, const OwBoss *b, int i, int ox, int oy) {
  const OwBossBody *o = &b->body[i];
  bool half = OwBossHalves(b), active = !half || i == (b->step & 1);
  int state = active || b->state >= kBossSplit ? b->state : kBossWalk;
  int t = b->timer, w = half ? 32 : 48, h = w, scale = half ? 2 : 3;
  if (state == kBossBeaten) {
    int s = t < 60 ? t : 60;
    w = h = 32 - 16 * s / 60, scale = w > 24 ? 2 : 1;
  }
  int bottom = (o->y >> 4) + oy, x = (o->x >> 4) + ox;
  if (x + w / 2 < 0 && state == kBossBeaten) return;
  if (state == kBossBeaten && ((o->x >> 4) < 0 || (o->x >> 4) > OwBossWidth(b))) return;  // Out of the door.
  bool open = OwBossFlags(b, i) & kBossOpen;
  if (state == kBossCrouch) {
    int s = t < 8 ? t : 8;
    h = h - h / 3 * s / 8, w += w / 8 * s / 8;
  } else if (state == kBossLand || open) {
    h = h * 7 / 8;
  } else if (state == kBossLeap) {
    h += half ? 2 : 4;
  }
  if (state == kBossSplit && t < kBossSplitFrames) x += t & 2 ? 1 + t / 40 : -1 - t / 40;
  if (state == kBossTremble) x += t & 4 ? 1 : -1, bottom -= t % 12 < 4 ? 3 : 0;
  if (state == kBossScrape) x += t % 16 < 6 ? -o->dir * 3 : 0;
  int stride = state == kBossCharge || (state == kBossBeaten && t > kBossExitFrame) ? 3 : state == kBossScrape ? 8 : 10;
  bool walks = state == kBossWalk || state == kBossCharge || state == kBossScrape || state == kBossSplit || state == kBossBeaten;
  int frame = walks ? (g_ow.clock / stride) & 1 : 0;
  bool flip = o->dir > 0;

  int row = l->y - (bottom - h);
  if (row >= 0 && row < h)
    for (int c = 0; c < w; c++) {
      int sx = c * 16 / w;
      uint32_t rgb = GoombaRgb(l->ppu, frame, flip ? 15 - sx : sx, row * 16 / h, open);
      if (!rgb) continue;
      if (b->flash & 2) rgb = (rgb >> 1 & 0x7f7f7f) + 0x7f7f7f;
      else if (OwBossSlowed(b)) rgb = (rgb >> 1 & 0x7f7f7f) + 0x203c7f;  // Blue.
      Dot(l, x - w / 2 + c, rgb & 0xffffff);
    }
  Art(l, x - 8 * scale, bottom - h - (open ? 2 : 4) * scale, open ? kCrownDown : kCrownUp, 16, 7, scale, false);
  if (open) {
    static const int8_t kOrbit[8][2] = {{-20, 0}, {-14, 3}, {0, 5}, {14, 3}, {20, 0}, {14, -3}, {0, -5}, {-14, -3}};
    for (int s = 0; s < 3; s++) {
      const int8_t *p = kOrbit[(g_ow.clock / 5 + s * 3) & 7];
      Art(l, x + p[0] * scale / 3 - 5, bottom - h - 7 * scale + p[1] - 2, kStar, 5, 5, 2, false);
    }
  }
  // Dust where his feet push: outwards while he gathers himself or lands, behind him when he scrapes.
  int dust = state == kBossLand ? t * 2 : state == kBossCrouch ? t % 16 : -1;
  if (dust >= 0)
    for (int side = -1; side <= 1; side += 2)
      Art(l, x + side * (w / 2 + dust) - 8, bottom - 9 - dust / 3, kPuff, 8, 5, 2, side > 0);
  if ((state == kBossScrape && t % 16 >= 4) || state == kBossCharge)
    Art(l, x - o->dir * (w / 2 + 6 + t % 8 * 2) - 8, bottom - 10 - t % 8, kPuff, 8, 5, 2, flip);
}

static const char *const kRing[] = {  // Hers.
  "....######....", "..##YYYYYY##..", ".#YYwwYYYYyY#.", ".#Yw######yY#.", "#YYw#....#yYY#", "#YY#......#yY#", "#YY#......#yY#",
  "#YY#......#yY#", "#YY#......#yY#", "#YYy#....#yyY#", ".#YY######yY#.", ".#YYYYYYyyyY#.", "..##YYYYYY##..", "....######....",
};

static const char *const kBubble[] = {".YY.", "YwoY", "YooY", ".YY."};

static uint32_t LavaRgb(Ppu *ppu, int x, int y) {  // The room's own: block 4 is its top, 5 the rest.
  int t = Lm_GetMap16RomAddr(y < 16 ? 4 : 5)[(x & 8) >> 2 | (y & 8) >> 3], s = t & 0x4000 ? x & 7 : 7 - (x & 7);
  const uint16_t *c = &ppu->vram[(PPU_bgTileAdr(ppu, 0) + (t & 0x3ff) * 16 + (t & 0x8000 ? 7 - (y & 7) : y & 7)) & 0x7fff];
  int i = (c[0] >> s & 1) | (c[0] >> (s + 8) & 1) << 1 | (c[8] >> s & 1) << 2 | (c[8] >> (s + 8) & 1) << 3;
  if (!i) return 0;
  uint32_t v = ppu->cgram[(t >> 10 & 7) * 16 + i];
  return 1u << 24 | (v & 31) << 19 | (v >> 5 & 31) << 11 | (v >> 10 & 31) << 3;
}

static void WendyLine(const Line *l) {
  int lava = OwArenaLava(), x, ring = OwArenaRing(&x);
  for (int p = 32; p < 256; p += 48)  // A pipe that shakes: its part of the picture, a pixel to the side.
    if (l->y >= 320 && l->y < 368 && OwArenaShakes(p)) {
      int d = g_ow.clock & 2 ? 1 : -1;
      memmove(l->out + p - 16 + d, l->out + p - 16, 32 * sizeof(*l->out));
    }
  if (ring) Art(l, x - 7, ring - 14, kRing, 14, 14, 1, g_ow.clock & 8);
  for (int i = 16; i < 240 && l->y >= lava && lava < 400; i++) {
    uint32_t rgb = LavaRgb(l->ppu, i, l->y - lava);
    if (l->y >= 400) l->ppu->bgBuffers[0].data[i + kPpuExtraLeftRight] = 0;  // The room's own surface has priority.
    if (rgb) Dot(l, i, rgb & 0xffffff);
  }
  if (lava < 400)  // Bubbles.
    for (int i = 0; i < 7; i++) Art(l, 24 + i * 31 + (i * 13 & 7), lava - (g_ow.clock / 2 + i * 9) % 24, kBubble, 4, 4, 1, i & 1);
}

// The drawbridge: timber over the tilting platform's own pixels, a chain at each end. Level, its top is at y 48 and it turns around (128, 80).
static const char *const kLink[] = {  // One link from the front, one from the side.
  ".####..", "#wsss#.", "#s##d#.", "#s##d#.", "#s##d#.", "#sddd#.", ".####..", "..#s#..", "..#s#..", "..#d#..", "..#d#..", "..#d#..",
};
static const char *const kShot[] = {  // An iron ball with a rivet.
  "...####...", ".##dddd##.", ".#dwssdd#.", "#dwwsdddd#", "#dssddddd#", "#ddddddid#", "#dddddiid#", ".#ddiiid#.", ".##dddd##.", "...####...",
};

static uint32_t IronColor(char c) {
  switch (c) {
  case 'w': return 0xe4ecf4;
  case 's': return 0x98a4b8;
  case 'd': return 0x586078;
  case 'i': return 0x383c54;
  default: return 0x181420;
  }
}

static void Iron(const Line *l, int x, int y, const char *const *rows, int h) {
  if (l->y < y || l->y >= y + h) return;
  for (const char *c = rows[l->y - y]; *c; c++, x++)
    if (*c != '.') Dot(l, x, IronColor(*c));
}

static uint32_t Timber(int u, int v) {  // u from the middle, v down from the top.
  int a = abs(u), plank = (a + 6) % 12, grain = (a * 7 + v * 5 + (a + 6) / 12 * 11) % 17;
  if (v < 1) return 0x2c1810;
  if (v < 11) {
    if (plank == 0) return 0x3c2014;
    if (v == 1) return 0xf0bc78;
    if (v > 8) return 0x7c4824;
    return plank == 1 ? 0xd89850 : grain < 3 ? 0x945828 : 0xb87838;
  }
  if (v < 16) {  // The iron band, with a rivet in every plank.
    if (v == 11 || v == 15) return IronColor('#');
    if (plank == 6 && (v == 13 || v == 12)) return IronColor(v == 12 ? 'w' : 's');
    return IronColor(v == 12 ? 's' : 'd');
  }
  int w = v - 16, brace = (a + w) % 32;  // Crossed beams underneath.
  if (a < 5) return a == 4 ? 0x24140e : u < -1 ? 0x9c6030 : 0x744020;
  if (brace < 7) return brace == 0 || brace == 6 ? 0x24140e : brace < 3 ? 0x8c5428 : 0x68381c;
  return (a + w * 3) % 23 == 0 ? 0x3c2418 : 0x301c18;
}

static void BridgeLine(const Line *l) {
  float turn = (misc_m7_rotation & 0x1ff) * (6.2831853f / 512), c = cosf(turn), s = sinf(turn);
  float dy = l->y - 80;
  for (int x = 0; x < kPpuXPixels; x++) {
    if (!(l->ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] & 0xff)) continue;
    int u = (int)floorf((x - 128) * c + dy * s), v = (int)floorf(-(x - 128) * s + dy * c) + 32;
    Dot(l, x, Timber(u, v));
  }
  int fall, broken = OwArenaBroken(&fall);
  for (int side = -1; side <= 1; side += 2) {
    int ex = 128 + (int)(side * 91 * c + 32 * s), ey = 80 + (int)(side * 91 * s - 32 * c);
    bool gone = side == broken;
    int bottom = gone ? -40 : ey - 4, link = ((l->y + 112) % 12 + 12) % 12, sway = 0;
    if (gone) sway = (int)(sinf(g_ow.clock * 0.05f) * (l->y + 112) / 12);
    if (l->y < bottom) Iron(l, ex - 3 + sway, l->y - link, kLink, 12);
    if (gone && fall && l->y >= bottom + fall && l->y < ey - 4 + fall) {  // The rest of it goes into the lava.
      int part = (l->y - bottom - fall) % 12;
      Iron(l, ex - 3 + side * fall / 6, l->y - part, kLink, 12);
    }
    if (l->y >= ey - 5 && l->y < ey + 3)  // The ring bolt.
      for (int x = -5; x <= 5; x++)
        if (abs(x) + abs(l->y - ey + 1) < 7) Dot(l, ex + x, IronColor(abs(x) + abs(l->y - ey + 1) == 6 ? '#' : x < 0 ? 's' : 'd'));
  }
  int px, balls = OwArenaHolds(&px);
  for (int i = 0; i < balls; i++) {
    int x = 128 + (int)((px - 128) * c + 32 * s), y = 80 + (int)((px - 128) * s - 32 * c);
    Iron(l, x - 5 + (2 * i - balls + 1) * 6, y - 41 + (g_ow.clock >> 3 & 1), kShot, 10);
  }
}

// The roof's stair turret, 36 x 48, behind everything. u from its left, v from its top. open: 0-18 px of the doorway.
static uint32_t Turret(int u, int v, int open) {
  int du = 2 * u - 35, dv = v < 25 ? 2 * (25 - v) : 0, r = du * du + dv * dv;  // Half pixels from the middle of the arch.
  if (v < 6 && (u / 6 & 1)) return 0;
  if (r < 18 * 18) {
    int door = u - 9 + open, plank = door % 6;
    if (u < 9 + open) return u == 8 + open && open < 18 ? 0x1c1008 : v > 44 ? 0x5c3c20 : 0x24140c + (v / 12) * 0x060302;  // Stairs, lit from below.
    if (v == 27 || v == 41) return IronColor('s');
    if (v == 28 || v == 42) return IronColor(plank == 3 ? 'w' : 'd');
    if (door > 12 && door < 16 && v > 32 && v < 37) return v == 33 ? 0xffe080 : 0xb87818;
    return !plank ? 0x3c2014 : plank == 1 ? 0xc88848 : (door * 7 + v * 5) % 17 < 3 ? 0x8c5428 : 0xa86c34;
  }
  if (r < 23 * 23) {  // The arch, with a line between its stones.
    int stone = (dv ? abs(du) - dv : v) & 15;
    return r >= 22 * 22 || stone < 2 ? 0x30301c : du < 0 ? 0xd0d098 : 0x98986c;
  }
  int row = v / 8, x = (u + (row & 1 ? 6 : 0)) % 12, y = v % 8;
  if (!u || u == 35 || !v || x == 11 || y == 7) return 0x28281c;
  int shade = (u > 26) + (y == 6 || x == 10) - (!y || !x);
  return shade < 0 ? 0xb0b078 : shade == 0 ? 0x888858 : shade == 1 ? 0x606040 : 0x484830;
}

static void RoofLine(const Line *l) {
  const OwBoss *b = &g_ow.bosses[g_ow.arena - 1];
  const OwBossShot *spark = &b->shot[7];
  int v = l->y - kRoofY + 48, step = b->step, row = l->y - kRoofY + 32;
  int open = step >= kFriendLeaves ? 18 - 18 * (step - kFriendLeaves) / (kFriendGone - kFriendLeaves) : IntMin(18, step);
  if (v >= 0 && v < 48) {
    unsigned who = b->spot[kFriendWho];
    OwVillagerLook look = {6 * b->spot[kFriendRole] + who % 6, who / 6 % 5, who / 30 % 8};  // As OwVillagerAppearance.
    int since = step - kFriendThrow, pose = since < -12 ? 0 : since < 48 ? (since + 12) % 12 < 8 && since >= 0 ? 12 : 11 : 6 + (step / 8 & 1);
    for (int u = 0; u < 36; u++) {
      int x = kFriendX - 18 + u, c = u - 10;
      if (l->ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] & 0xff) continue;
      uint32_t rgb = Turret(u, v, open);
      if (row >= 0 && c >= 0 && c < 16 && u < 9 + open) {
        unsigned i = kVillagerRow[kVillagerFrame[look.design][pose][row]][15 - c];
        if (i) rgb = OwVillagerColor(look, i);
      }
      if (rgb) Dot(l, x, rgb);
    }
  }
  if (spark->life) Art(l, spark->x - 5, spark->pad - 5, kStar, 5, 5, 2, false);
}

// Ticket 273: who will stand in the roof's door waits in the last lantern room. shortcut: one friend a zone, the closest of those who are there.
static void FriendLine(const Line *l, int cam) {
  int x, feet, role, level;
  unsigned players = OwLastLantern(&x, &feet), row = l->y - feet + 32;
  if (!players || row >= 32) return;
  unsigned who = OwArenaFriend(players, &role, &level);
  OwVillagerLook look = {6 * role + who % 6, who / 6 % 5, who / 30 % 8};
  for (int c = 0; c < 16; c++) {
    unsigned i = kVillagerRow[kVillagerFrame[look.design][0][row]][15 - c];
    if (i) Dot(l, x - cam - 8 + c, OwVillagerColor(look, i));
  }
}

// ---- Reznor's room: the bridge, the wheel and who sits on it.

static const char *const kReznor[2][kReznorHigh + 2] = {
  {
    ".....#.....##.#####.............", "....#w##..#wy#YYRYY##...........", ".....#yy#.#wy#RRRRRRR#..........", ".....#wyy###wy#rrrRRRYY.........",
    "......#wyy##wyy#rrrrRRR#........", "......#wwyy#wwy#rrrrrRR#........", "..##..##wwy#wwyy#rrrrRRYY.......", ".#wy##a#www#wwyy#rrrrrRR#.......",
    ".#wyy#aa#w##w####rrrrrRR#.......", ".#wwyy#ab#bb#bbbc#rrrRRR#.......", "..#ww##ba###bbbcc#rrRRRYY.......", "..###yy#ww#ccbccc#RRRRRR#.......",
    ".#yyyyy#bw#cccccc#RRRRRR##......", ".#yyyyy#cbccccdcd#RRRRR#bb#.###.", ".#ooooo#c###cdcdd#RRRRYYbbb#bbc#", ".#o######cdcdddd#RRRRR#bbbcb#c#.",
    "..#####ccdcdddd#RRRRR#bbbcbc##..", "......###ddd###RRRYY#bbbcbcc#...", ".........####b#####bbbbcbccc#...", "............#yyyyyybcbcccccc#...",
    "............#yyyyyycbccccdcd#...", "............######obc######d#...", "...........#aaaaab#c#aaaabb##...", "..........#aaabbbbc#aababbcb#...",
    "..........#babbcbcc#abbbbccc#...", "..........#bbbccccd#bbcbccdd#...", "...........#wcwdwd#d#wcwcwd#....", "............######.####dd##.....",
  },
  {
    "....#wy##.#w##YYRYY##...........", ".....#wyy##wy##RRRRRR#..........", "......#wyyy#wyy#rrrRRYY.........", "..##..#wwwy#wwyy#rrrRRR#........",
    ".#wy##a#www#wwy#rrrrrRR#........", ".#wyy#aa#ww#ww#b#rrrrrRYY.......", ".#wwyy#a#w#b##bbb#rrrrRR#.......", "..#ww##ab###bbcbc#rrrrRR#.......",
    "..###yy#ww#cbcccc#rrrRRR#.......", ".#yyyyy#bw#bccccd#rRRRRYY.......", ".#yyyyy#bccccccdc#RRRRRR#.......", ".#ooooo#ccccdcddd#RRRRRR#.......",
    ".#oommmmmmmdcddd#RRRRRR#a#......", "..##mmmmmmmdddd#RRRRRRYYbb#.###.", "....mmrYrmm####RRRRRRR#bbbb#bbc#", "....#######b#RRRRRYY##bbbbcb#c#.",
    "...#abbbbcbcc##RRR##bbbbbcbc##..", "...#bbccccddd#a###bbbbbbcbcc#...", "....##cdddd##boooobbbbbcbccc#...", "......#####.#yyyyyybcbcccccc#...",
    "............#yyyyyycbccccdcd#...", "............######obc######d#...", "...........#aaaaab#c#aaaabb##...", "..........#aaabbbbc#aababbcb#...",
    "..........#babbcbcc#abbbbccc#...", "..........#bbbccccd#bbcbccdd#...", "...........#wcwdwd#d#wcwcwd#....", "............######.####dd##.....",
  },
};
static const char *const kFire[] = {
  "...RR..R..", "..RrrRR...", ".RrYYrrRR.", "RrYYwYrrR.", "RrYwwwYrrR", "RrYwwwYYrR", "RrYYwYYrR.", ".RrYYYrrR.", "..RrrrrR..", "...RRRR...",
};

static uint32_t ReznorColor(char c) {
  switch (c) {
  case 'a': return 0xc8e870;
  case 'b': return 0x78b848;
  case 'c': return 0x3c783c;
  case 'd': return 0x244c38;
  case 'w': return 0xfff8e0;
  case 'y': return 0xe0c088;
  case 'o': return 0xa07850;
  case 'r': return 0xf06030;
  case 'R': return 0xb03028;
  case 'Y': return 0xffc840;
  case 'm': return 0x701828;
  default: return 0x1c1420;
  }
}

// w x h, top left at x, y; `flip` to the right, `over` upside down.
static void Beast(const Line *l, int x, int y, const char *const *rows, int w, int h, bool flip, bool over, bool white) {
  int row = l->y - y;
  if (row < 0 || row >= h) return;
  const char *s = rows[over ? h - 1 - row : row];
  for (int i = 0; i < w; i++) {
    char c = s[flip ? w - 1 - i : i];
    if (c != '.') Dot(l, x + i, white && c != '#' ? 0xffffff : ReznorColor(c));
  }
}

static uint32_t SeatRgb(int u, int v) {  // 32 x kReznorDeep: dressed stone in a golden frame.
  if (!u || u == kReznorWide - 1 || !v || v == kReznorDeep - 1) return 0x1c1420;
  if (v < 3) return v == 1 ? 0xffe888 : 0xe0a830;
  if (v == 3 || v == kReznorDeep - 2) return 0x584058;
  int s = (u - 1) % 10;
  return s == 9 ? 0x584058 : s < 1 || v == 4 ? 0xc8c0d0 : v == kReznorDeep - 3 || s == 8 ? 0x787088 : 0x9890a8;
}

static bool ReznorNear(int *left, int *floor, int *hub_x, int *hub_y) {  // Window px of the room's corner, and the hub from there.
  int room;
  const OwFortPart *g = Guard(&room);
  if (!g || g_ow.arena || !g_ow.active) return false;
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, kFortCastle);
  const OwFortRoom *r = &OwFortDefAt(kFortCastle)->room[room - 1];
  *left = (s->x + r->x - g_ow.window_x0) * 16, *floor = (s->y + g->c - 1 - g_ow.window_y0) * 16;
  *hub_x = (g->x - r->x) * 16, *hub_y = (g->y - g->c + 1) * 16;
  return abs(*left + 144 - (int16)mirror_current_layer1_xpos - 128) < 640 && abs(*floor - (int16)mirror_current_layer1_ypos - 112) < 400;
}

static void ReznorLine(const Line *in, int cam) {
  int left, floor, hub_x, hub_y;
  if (!ReznorNear(&left, &floor, &hub_x, &hub_y)) return;
  Line line = {in->ppu, in->out, in->y - floor}, *l = &line;
  int ox = left - cam;
  if (l->y < hub_y - 80 || l->y >= 20) return;
  OwBoss idle;
  const OwBoss *b = Reznor();
  if (!b) {
    OwReznorBegin(&idle, &(OwArena){0}, hub_x, hub_y);
    b = &idle;
  }
  bool gone = b == &idle && g_ow.story.minis & kOwMiniReznor;
  int t = b->timer;
  for (int i = 0; i < 2 * kReznorPairs; i++) {  // Larry's timber again, tile by tile.
    int k = i < kReznorPairs ? kReznorPairs - 1 - i : i - kReznorPairs, u = (i - kReznorPairs) * 16, down = 0, shake = 0;
    int since = b->step == kReznorPairs ? 99 : kReznorPair - b->bomb_wait;  // With more players the first half of the wait is a rest.
    if (k == b->step && b->bomb_wait && b->bomb_wait <= 40) shake = b->bomb_wait & 4 ? 1 : -1;
    if (k < b->step) {
      if (k != b->step - 1 || since < 0 || since > 14) continue;
      down = since * since / 8;
    }
    int v = l->y - down;
    if (v < 0 || v > 15 || l->y > 18) continue;
    for (int c = 0; c < 16; c++) Dot(l, ox + hub_x + u + c + shake, Timber(u + c, v));
  }
  int up = 0, px[kReznors], top[kReznors];
  for (int i = 0; i < kReznors; i++) OwReznorPlatform(b, i, 0, &px[i], &top[i]);
  up = (top[0] + top[2]) / 2 - hub_y;
  if (!gone && l->y >= hub_y - 80) {
    int cy = hub_y + up, dy = l->y - cy;
    for (int dx = -52; dx <= 52; dx++) {
      int r = dx * dx + dy * dy;
      if (r < 100) {  // The hub, with a golden cap.
        Dot(l, ox + hub_x + dx, r >= 81 ? IronColor('#') : r < 16 ? (dx + dy < -1 ? 0xffe888 : 0xc88820) : IronColor(r < 25 ? '#' : dx + dy < -4 ? 's' : 'd'));
        continue;
      }
      char c = 0;
      if (r >= 45 * 45 && r < 50 * 50) c = r < 46 * 46 || r >= 49 * 49 ? '#' : dx + dy < 0 ? 's' : 'd';
      for (int i = 0; i < 2 && !c; i++) {
        int sx = px[i] - hub_x, sy = top[i] - cy, d = dx * sy - dy * sx, a = abs(d) / kReznorRadius;
        if (r < 46 * 46 && a < 3) c = a == 2 ? '#' : d < 0 ? 's' : 'd';
      }
      if (c) Dot(l, ox + hub_x + dx, IronColor(c));
    }
    for (int i = 0; i < kReznors; i++) {
      bool sits = b->spots >> i & 1;
      int bump = b->open_hits[i] && b->open_hits[i] < 10 ? (b->open_hits[i] < 5 ? b->open_hits[i] : 10 - b->open_hits[i]) : 0;
      int near = -1;
      for (int p = 0; p < kOwPlayers; p++)
        if (b->players >> p & 1 && (near < 0 || abs(b->px[p] - px[i]) < abs(b->px[near] - px[i]))) near = p;
      bool open = b->state == kBossWalk && (b->spot[i] <= kReznorLift || b->spot[i] > kReznorEvery - 12);
      if (sits) {
        bool right = near >= 0 && b->px[near] > px[i];
        bool charging = open && b->spot[i] <= kReznorLift;
        int x = ox + px[i], y = top[i] - kReznorHigh - 1 - (b != &idle && (t + i * 9) % 48 < 6);
        Beast(l, x - 16, y, kReznor[open], 32, kReznorHigh + 2, right, false, charging && (b->spot[i] & 4));
        if (charging) {
          static const char *const ember[] = {
            "...#...", ".##Y#..", ".#wY##.", "#YwwYr#", "#YwYYr#", ".#Yrr#.", "..###..",
          };
          Art(l, x + (right ? 13 : -13) - 3, y + 10 - (b->spot[i] >> 2 & 1), ember, 7, 7, 1, right);
        }
      }
      int v = l->y - top[i] + bump;
      for (int u = 0; u < kReznorWide && (unsigned)v < kReznorDeep; u++) Dot(l, ox + px[i] - kReznorWide / 2 + u, SeatRgb(u, v));
    }
  }
  if (gone || b == &idle) return;
  for (int i = 0; i < kReznors; i++) {
    int a = b->open_hits[i], x, y;
    if (a && a < 90 && !(b->spots >> i & 1) && l->y < 18) {  // Over the edge, feet up, and into the lava.
      OwReznorPlatform(b, i, a, &x, &y);
      Beast(l, ox + x - 16, y - kReznorHigh - 4 * a + a * a / 8, kReznor[1], 32, kReznorHigh + 2, false, true, a < 6);
    }
    if (OwReznorBall(b, i, &x, &y)) Beast(l, ox + x - 5, y - 5, kFire, 10, 10, g_ow.clock & 4, g_ow.clock & 8, false);
  }
}

// ---- Big Boo and his blocks.

static void Mix(const Line *l, int x, uint32_t rgb, int part) {  // part: of kBooSolid.
  Ppu *ppu = l->ppu;
  if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight) return;
  uint32_t was = l->out[x], now;
  Dot(l, x, rgb);
  if ((now = l->out[x]) == was || part >= kBooSolid) return;
  uint32_t mix = 0;
  for (int i = 0; i < 24; i += 8) mix |= (((was >> i & 255) * (kBooSolid - part) + (now >> i & 255) * part) / kBooSolid) << i;
  l->out[x] = mix;
}

static bool In(int x, int y, int rx, int ry) { return x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry; }

// He looks to the left. x, y: from his middle. face: 0 with his tongue out, 1 behind his hands, 2 hurt. 0: nothing there.
static uint32_t BigBooRgb(int x, int y, int face) {
  enum { kLine = 0x202850 };
  static const uint32_t kSkin[5] = {0xffffff, 0xf0f4ff, 0xc8d0f0, 0x98a0d0, 0x6870a8};
  const int hx[2] = {face == 1 ? -21 : -25, face == 1 ? -4 : 12}, hy[2] = {face == 1 ? -5 : 10, face == 1 ? -5 : 13};
  for (int i = 0; i < 2; i++) {  // His hands, in front.
    int u = x - hx[i], v = y - hy[i];
    if (!In(u, v, 9, 7)) continue;
    if (!In(u, v, 8, 6) || (v > 0 && (u == -2 || u == 3) && v > 2)) return kLine;
    return kSkin[u + 2 * v < -6 ? 0 : u + 2 * v < 6 ? 1 : 2];
  }
  bool body = In(x, y, 30, 29), tail = x > 0 && In(x - 26, y - 10 + (x - 20) / 2, 11, 8);
  if (!body && !tail) return 0;
  if (!(In(x, y, 28, 27) || (tail && In(x - 26, y - 10 + (x - 20) / 2, 9, 6)))) return kLine;
  if (face != 1) {
    for (int i = 0; i < 2; i++) {
      int u = x + 17 - i * 14, v = y + 8;
      if (face == 2 && abs(v) < 6 && (abs(abs(v) - (i ? 5 - u : u + 5)) < 2) && abs(u) < 6) return kLine;  // Screwed up tight.
      if (!face && In(u - v / 4, v, 4, 8)) return In(u - v / 4 + 1, v + 4, 1, 2) ? 0xffffff : v < -5 ? kLine : 0x101020;
      if (!face && v >= -13 + (i ? -u : u) / 3 && v < -10 + (i ? -u : u) / 3 && abs(u) < 7) return kLine;  // A frown.
    }
    int u = x + 11, v = y - 9;
    if (v > -7 && In(u, v + 4, 13, 14)) {
      if (!In(u, v + 4, 12, 13) || v < -5) return kLine;
      if (v < 1 && (abs(u - 7) < 4 - (v + 5) / 2 || abs(u + 7) < 4 - (v + 5) / 2)) return 0xffffff;  // Two fangs.
      return In(u + 2, v - 6, 8, 6) ? (v < 2 ? 0xff98a0 : 0xe84860) : 0x701030;
    }
  } else if (y > 6 && y < 9 && abs(x + 12) < 7) {
    return kLine;
  }
  int lit = x * 2 + y * 3;
  return lit < -45 ? kSkin[0] : lit < 28 ? kSkin[1] : lit < 58 ? kSkin[2] : lit < 80 ? kSkin[3] : kSkin[4];
}

static const char *const kThrown[] = {
  "################", "#VVVVVVVVVVVVVv#", "#VLVVVVVVVVVVvp#", "#VVVVVVVVVVVVvp#", "#VVVVVVYYVVVVvp#", "#VVVVVYYYYVVVvp#", "#VVVVYYLLYYVVvp#", "#VVVYYLYYLYYVvp#",
  "#VVVyYYYYYYyVvp#", "#VVVVyYYYYyVVvp#", "#VVVVVyYYyVVVvp#", "#VVVVVVyyVVVVvp#", "#VVVVVVVVVVVVvp#", "#Vvvvvvvvvvvvvp#", "#vppppppppppppp#", "################",
};

static uint32_t BlockColor(char c, bool bright) {
  switch (c) {
  case 'V': return bright ? 0xc8a8ff : 0x9068e0;
  case 'v': return bright ? 0x9068e0 : 0x6840b0;
  case 'p': return 0x402878;
  case 'L': return 0xffffff;
  case 'Y': return 0xffe060;
  case 'y': return 0xc89020;
  default: return 0x1c1420;
  }
}

// The stock Koopa's two overlapping tiles. Only the captain is doubled.
static void KoopaLine(const Line *l, int cx, int dir, int scale, int frame, int state, int timer, bool flash) {
  bool shell = state == kBossCharge || state == kBossCrouch || state == kBossBeaten;
  int row = l->y + (shell ? 16 : 32) * scale;
  if (row >= 0 && l->y < 0) {
    int y = row / scale;
    for (int x = 0; x < 16 * scale; x++) {
      int u = x / scale, palette = scale == 1 ? 0xd0 : 0xc0;
      uint32_t rgb = 0;
      if (shell) rgb = SpriteRgb(l->ppu, 0x8c, palette, u, y);
      else {
        if (y < 16) rgb = SpriteRgb(l->ppu, 0x82, palette, u, y);
        if (y >= 16) rgb = SpriteRgb(l->ppu, 0xa0 + frame * 2, palette, u, y - 16);
      }
      if (rgb) Dot(l, cx + dir * (8 * scale - x), flash ? 0xffffff : rgb);
    }
  }
  if (scale == 1) return;
  if (state == kBossWalk && l->y >= -32 && l->y < -3) {
    int y = l->y + 32, w = y < 19 ? 8 : 8 - (y - 19) * 3 / 4;
    for (int i = -w; i <= w; i++) {
      int d = abs(i);
      Dot(l, cx + dir * (14 + i), d == w || !y ? 0x271827 : d >= w - 2 || y < 4 ? 0xffca52 :
          d + abs(y - 13) < 5 ? 0xffefac : i < 0 ? 0xa73529 : 0xe65932);
    }
  } else if (state == kBossCall) {
    for (int i = 9; i < 31; i++) {
      int d = abs(l->y + 30), h = i < 20 ? 2 : i - 18;
      if (d <= h) Dot(l, cx + dir * i, d == h || i == 30 ? 0x45201a : d < 2 ? 0xfffba6 : 0xfbad28);
    }
  } else if (state == kBossCrouch) {
    OwBossRushLine(l, cx + dir * 16, -16, dir, timer);
  } else if (state == kBossDizzy) {
    for (int i = 0; i < 3; i++) {
      int t = (timer + 12 * i) % 36;
      int dy = abs(l->y + 52 + abs(t - 18) / 4);
      for (int j = -3; j <= 3; j++)
        if (abs(j) + dy <= 3) Dot(l, cx + t - 18 + j, 0xffed56);
    }
  }
}

static void BigBooLines(const Line *in, int cam) {
  for (int n = 0; n < kOwBossSlots && !g_ow.arena; n++) {
    const OwBoss *b = &g_ow.bosses[n];
    int64_t left = ((int64_t)b->arena.x0 - g_ow.window_x0) * 16 - cam;
    if (left > 1024 || left < -1024) continue;
    if (b->kind == kOwBossCaptain) {
      Line line = {in->ppu, in->out, in->y - OriginY(b)};
      for (int i = 0; i < 2; i++)
        if (b->shot[i].life && b->hp) KoopaLine(&line, left + b->shot[i].x, b->shot[i].vx, 1, b->timer >> 3 & 1, 0, 0, false);
      KoopaLine(&line, left + (b->body[0].x >> 4), b->body[0].dir, 2, b->timer >> 3 & 1, b->state, b->timer, b->flash & 2);
      continue;
    }
    if (OwBossSide(b)) {
      OwSideLine(&(Line){in->ppu, in->out, in->y - OriginY(b)}, b, left);
      continue;
    }
    if (b->kind != kOwBossBigBoo) continue;
    int ox = (int)left, shown = OwBigBooShown(b);
    Line line = {in->ppu, in->out, in->y - OriginY(b)}, *l = &line;
    if (l->y >= 0 || l->y < -b->arena.height * 16) continue;
    for (int i = 0; i < kOwBossShots; i++) {
      const OwBossShot *s = &b->shot[i];
      int x = ox + (s->x >> 4), row = l->y - (b->spot[i] >> 4) + 16, broken = kBlockBack - s->life;
      if (!s->life) continue;
      if (s->life > kBlockFlies) {  // It bursts, and comes back at its place.
        for (int k = 0; k < 4 && broken < 20; k++)
          for (int u = 0, v = row - (k & 2 ? 9 : 1) + (24 * broken - 2 * broken * broken) / 16; u < 5 && (unsigned)v < 5; u++)
            Dot(l, x + (k & 1 ? 2 + broken : -7 - broken) + u, BlockColor(u && u < 4 && v && v < 4 ? 'v' : '#', false));
        continue;
      }
      if ((unsigned)row < 16)
        for (int u = 0; u < 16; u++)
          Dot(l, x - 8 + u, BlockColor(kThrown[row][u], s->life == kBlockFlies ? g_ow.clock & 4 : g_ow.clock % 64 < 6));
    }
    if (!shown) continue;
    int bx = ox + (b->body[0].x >> 4), by = b->body[0].y >> 4, face = b->state == kBossBeaten || b->step == kBooHurt ? 2 : b->step == kBooOut ? 0 : 1;
    if (face == 2 && b->timer < 40) bx += b->timer & 2 ? 2 : -2;
    if (b->state == kBossBeaten) by -= b->timer / 3;
    int size = b->state == kBossBeaten && b->timer > 60 ? IntMin(b->timer - 60, 48) : 0;  // Smaller and smaller, and away.
    for (int u = -40; u < 40 && abs(l->y - by) < 34; u++) {
      int x = u * 64 / (64 - size), y = (l->y - by) * 64 / (64 - size);
      uint32_t rgb = BigBooRgb(b->body[0].dir > 0 ? -x : x, y, face);
      if (rgb) Mix(l, bx + u, face == 2 && b->flash & 2 ? 0xffffff : rgb, shown);
    }
    for (int i = 0; i < OwBigBooRing(b); i++) {
      int rx, ry;
      OwBigBooRinger(b, i, &rx, &ry);
      for (int u = 0; u < 16 && (unsigned)(l->y - ry + 8) < 16; u++) {
        uint16_t c = OwBooPixel(u, l->y - ry + 8, b->body[0].dir < 0);
        if (c) Mix(l, ox + rx - 8 + u, (c & 31) << 19 | (c >> 5 & 31) << 11 | (c >> 10 & 31) << 3, shown);
      }
    }
  }
}

// A Koopaling is the stock game's own sprite or mode 7 picture: what of his box isn't empty, a pipe or a player turns blue.
static void ChillLine(const Line *l, int cam) {
  int x, feet, color;
  if (!OwArenaChilled(&x, &feet, &color) || l->y >= feet || l->y < feet - 40) return;
  for (int i = x - cam - 20; i < x - cam + 20; i++) {
    if (i < -l->ppu->extraLeftRight || i >= kPpuXPixels + l->ppu->extraLeftRight) continue;
    uint32_t was = l->out[i];
    int c = l->ppu->bgBuffers[0].data[i + kPpuExtraLeftRight] & 0xff;
    if (c >= color && c >> 4 != 8) l->out[i] = (was >> 1 & 0x7f7f7f) + 0x203c7f;
  }
}

bool OwBossDrawn(void) {
  int unused[4];
  for (int i = 0; i < kOwBossSlots; i++)
    if ((g_ow.bosses[i].kind == kOwBossBigBoo || OwBossSide(&g_ow.bosses[i])) && !g_ow.arena) return true;
  if (ReznorNear(unused, unused + 1, unused + 2, unused + 3)) return true;
  if (OwArenaChilled(unused, unused + 1, unused + 2) || OwLastLantern(unused, unused + 1)) return true;
  if (g_ow.arena && (OwArenaRoof() || OwArenaLava() || OwArenaBridge())) return true;
  for (int i = 0; i < kOwBossSlots; i++)
    if (g_ow.bosses[i].kind && g_ow.bosses[i].state != kBossCountdown && !OwBossOpenRoom(&g_ow.bosses[i]) && !kOwBossDefs[g_ow.bosses[i].kind].level) return true;
  return false;
}

void OwBossDrawLine(Ppu *ppu, uint32_t *line, int y) {
  int cam = (int16)mirror_current_layer1_xpos;
  Line l = {ppu, line, y + (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y)};
  if (g_ow.arena && OwArenaLava()) WendyLine(&l);
  if (g_ow.arena && OwArenaBridge()) BridgeLine(&l);
  if (OwArenaRoof()) RoofLine(&l);
  ChillLine(&l, cam);
  HallWarningLine(&l, cam);
  FriendLine(&l, cam);
  ReznorLine(&l, cam);
  BigBooLines(&l, cam);
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    int64_t left = ((int64_t)b->arena.x0 - g_ow.window_x0) * 16 - cam;
    if (!b->kind || OwBossOpenRoom(b) || kOwBossDefs[b->kind].level || b->state == kBossCountdown || left > 1024 || left + OwBossWidth(b) < -512) continue;
    int ox = (int)left, oy = OriginY(b);
    if (l.y > oy || l.y < oy - (b->arena.height + 2) * 16) continue;
    if (b->state == kBossTremble)
      for (int s = 0; s < b->spots; s++) {
        int drop = b->arena.height * 16;
        for (int c = 0; c < 4; c++)
          Art(&l, ox + b->spot[s] - 14 + c * 7, oy - drop + (b->timer * 3 + c * 37 + s * 11) % drop, kChip, 4, 4, 2, c & 1);
        if (l.y >= oy - 2)  // The growing shadow of what is coming.
          for (int x = -b->timer / 6; x <= b->timer / 6; x++) Dot(&l, ox + b->spot[s] + x, 0x1c1420);
      }
    for (int s = 0; s < kOwBossShots; s++)
      if (b->shot[s].life && (b->shot[s].life > 8 || b->shot[s].life & 1))
        Art(&l, ox + b->shot[s].x - 8, oy - 12 + (b->timer >> 2 & 1), kWave, 16, 12, 1, b->shot[s].vx < 0);
    for (int j = 1; j >= 0; j--)
      if (b->body[j].alive) DrawBody(&l, b, j, ox, oy);
    if (b->state == kBossBeaten && b->timer >= 90)  // Only a picture: the key was given on frame 0.
      Art(&l, ox + OwBossWidth(b) / 2 - 8, oy - 116 + (b->timer - 90) * 5 / 4, kKey, 8, 14, 2, false);
  }
}

// ---- SMW_OW_SCRIPT=34: win with stomps only. 35: stand still until the first wipe, then win. The stronghold's scripts
// use it too, once their fight is on. SMW_OW_LAG=n: it sees the boss n frames late, up to 63, like a person. With a sword in
// hand it uses that.

bool OwBossScript(int script, uint32_t *pad) {
  static int wipes, seen_state = -1;
  static unsigned tick;
  static OwArena room;
  enum { kRight = 0x80, kLeft = 0x40, kUse = kPadPlace, kJump = 1 };
  *pad = 0;
  tick++;
  room = g_ow.bosses[0].kind ? g_ow.bosses[0].arena : room.height ? room : g_test;
  if (!g_ow.booted || misc_game_mode != 20 || !room.height || g_ow.clock < 200) return true;
  int player = OwZoneLocalPlayer(), slot = 0;
  for (int s = 0; s < OwZoneSlots(); s++)
    if (OwZonePlayer(s) == player) slot = s;
  int px = (int16) * (uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8 + (g_ow.window_x0 - room.x0) * 16;
  int air = *SmwPlayerCtxByte(slot, &player_in_air_flag), vy = (int8)*SmwPlayerCtxByte(slot, &player_yspeed);
  static OwBoss seen[64];
  static int lag = -1;
  if (lag < 0) lag = getenv("SMW_OW_LAG") ? atoi(getenv("SMW_OW_LAG")) & 63 : 0;
  seen[tick & 63] = g_ow.bosses[0];
  const OwBoss *b = &seen[(tick - lag) & 63];
  int state = b->kind ? b->state : -1;
  if (state == kBossWipe && seen_state != kBossWipe) wipes++;
  seen_state = state;
  int width = (room.x1 - room.x0 + 1) * 16, to = px;
  bool jump = false;
  if (!b->kind) {
    if (g_ow.story.beaten & 1) return true;  // Won: stay.
    to = -24;
    if (px > -48 && px < 0 && tick % 30 == 0) *pad = kUse;
  } else if (!(OwBossAlive(b) >> player & 1) || (script == 35 && !wipes)) {
    return true;
  } else {
    int active = OwBossHalves(b) ? b->step & 1 : 0;
    const OwBossBody *o = &b->body[active];
    int bx = o->x >> 4, half = OwBossHalves(b) ? 16 : 24, dir = px < bx ? -1 : 1;
    bool blade = OwItem(OwInvSelectedItem(&g_ow.inv[slot]))->tool.kind == kToolMelee;
    if (blade && (b->state == kBossLand || OwBossFlags(b, active) & kBossOpen)) {
      to = px < bx ? bx - half - 10 : bx + half + 10;
      if (abs(px - bx) < half + 16) {
        to = px;
        *pad |= tick % 24 < 2 ? px < bx ? kRight : kLeft : tick % 24 == 2 ? kPadBreak : 0;
      }
    } else if (OwBossFlags(b, active) & kBossOpen) {
      to = bx;
      if (!air && abs(px - bx) < half + 16) to = px < bx ? bx - 90 : bx + 90;  // Room for the jump first.
      else jump = !b->hit_wait[player] && abs(px - bx) < half + 32;
    } else {
      // Keep away; run under him when there is no room left.
      if (b->state == kBossLeap) {
        int left = kOwBossDefs[b->kind].states[kBossLeap].frames[b->phase] - b->timer;
        bx = (o->x + o->vx * left) >> 4;
        dir = bx < width / 3 ? 1 : bx > width * 2 / 3 ? -1 : px < bx ? -1 : 1;
      }
      to = b->state == kBossCrouch ? px : bx + dir * (blade ? 72 : 100);
      if (to < 56) to = 56;
      if (to > width - 56) to = width - 56;
      if (b->state == kBossCharge) to = px - o->dir * 60;
      if (b->state == kBossCharge && abs(px - bx) < 72 && (bx < px) == (o->dir > 0)) jump = true;
      for (int i = 0; i < 2; i++)  // Anyone walking into the corner is jumped.
        if (b->body[i].alive && !b->body[i].y && abs((b->body[i].x >> 4) - px) < half + 26) jump = true, to = px < width / 2 ? px + 80 : px - 80;
    }
    for (int i = 0; i < kOwBossShots; i++) {
      int d = (px - b->shot[i].x) * b->shot[i].vx;
      if (b->shot[i].life && d > 0 && d < 72) jump = true;
    }
    for (int k = 0; k < 12; k++)
      if (spr_current_status[k] >= 8 && spr_spriteid[k] == kOwSprGoomba &&
          abs((int16)GetSprXPos(k) + 8 + (g_ow.window_x0 - room.x0) * 16 - px) < 34)
        jump = true;
  }
  if (to < px - 6) *pad |= kLeft;
  if (to > px + 6) *pad |= kRight;
  static bool held;
  if (jump && !air && held) jump = false;  // SMW wants a fresh press.
  if (air && vy < 0 && held) jump = true;  // Full height, but a low bounce for the second stomp of an opening.
  if (air && b->kind && b->open_hits[player]) jump = false;
  held = jump;
  if (jump) *pad |= kJump;
  if (b->kind && abs(to - px) > 30) *pad |= 2;  // Run.
  return true;
}

// ---- The test player for Big Boo: takes the nearest block, keeps out of his way, and throws when he is in line. SMW_OW_LAG as below.

void OwBigBooScript(int slot, uint32_t *pad) {
  enum { kRight = 0x80, kLeft = 0x40, kJump = 1, kRun = 2, kUp = 0x10 };
  static OwBoss seen[64];
  static unsigned tick;
  static int lag = -1, let;
  if (lag < 0) lag = getenv("SMW_OW_LAG") ? atoi(getenv("SMW_OW_LAG")) & 63 : 12;
  int player = OwZonePlayer(slot), f = g_ow.forts.man[player].fort - 1;
  const OwBoss *now = f < kFortHouse ? NULL : SideBoss(OwFortDefAt(f)->number), *b = &seen[(tick + 1 - lag) & 63];
  *pad = 0, tick++;
  if (now) seen[tick & 63] = *now;
  else memset(&seen[tick & 63], 0, sizeof(OwBoss));
  if (!now || !b->kind || !(now->players >> player & 1)) return;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8 - OriginX(now), feet = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32 - OriginY(now);
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag) != 0, right = *SmwPlayerCtxByte(slot, &player_facing_direction) != 0;
  int bx = b->body[0].x >> 4, by = b->body[0].y >> 4, vx = b->body[0].vx, dx = bx - x, wide = OwBossWidth(now), held = OwBigBooHeld(now, player), to = x;
  bool out = b->state == kBossWalk && (b->step == kBooFadeIn || b->step == kBooOut), low = by > -76;
  if (held < 0) {
    int best = 9999;
    for (int i = 0; i < kOwBossShots; i++) {
      int at = now->shot[i].x / 16, far = abs(at - x) + (out && abs(at - bx) < 50 && low ? 400 : 0);
      if (now->shot[i].life == kBlockLies && !now->shot[i].hit && far < best) best = far, to = at;
    }
    *pad |= abs(to - x) < 30 && !let ? kRun : 0;
    if (best > 400) to = x;
  } else {
    *pad |= kRun;
    if (out) to = bx + (dx < 0 ? 90 : -90);  // A good distance to throw from.
    if (to < 30 || to > wide - 30) to = x;
    if (b->step == kBooOut && now->step == kBooOut) {
      bool level = by > -52 && abs(dx) > 36 && abs(dx) < 120, over = abs(dx + vx * 12 / 16) < 16 && by < -70;
      if (level && right != (dx > 0)) to = x + (dx > 0 ? 9 : -9);
      else if (level && !air) let = 8;
      else if (over && !air) let = 8, *pad |= kUp;
    }
  }
  if (let) let--, *pad &= ~kRun;
  if (let > 5 && by < -70) *pad |= kUp;
  if (out && abs(dx) < 80 && by < -60 && dx * b->body[0].dir < 0) {  // Under him while he is still high.
    to = x + (dx > 0 ? 100 : -100);
    if (!let) *pad |= kRun;
  } else if (out && low && abs(dx) < 80 && !let) {  // Away from him, or over him in a corner.
    to = x + (dx > 0 ? -40 : 40), *pad |= kRun;
    if (to < 26 || to > wide - 26) to = bx + (dx > 0 ? 80 : -80), *pad |= abs(dx) < 66 ? kJump : 0;
  }
  if (to < x - 3) *pad |= kLeft;
  if (to > x + 3) *pad |= kRight;
  if (!air && tick % 24 == 0) *pad &= ~kJump;
}

// ---- The test player for Reznor. SMW_OW_LAG=n: it takes what was n frames ago for the present.

static bool Floor(const OwBoss *b, int x) {  // Px from the room's corner: something firm at the bridge's height or over it.
  int hub = b->body[0].x >> 4, d = (x < hub ? hub - 1 - x : x - hub) / 16;
  return x >= 34 && x < 2 * hub - 34 && d >= b->step;
}

void OwReznorScript(int slot, bool blade, uint32_t *pad) {
  enum { kRight = 0x80, kLeft = 0x40, kJump = 1 };
  static OwBoss seen[64];
  static unsigned tick, air_for;
  static int lag = -1, swing;
  if (lag < 0) lag = getenv("SMW_OW_LAG") ? atoi(getenv("SMW_OW_LAG")) & 63 : 0;
  *pad = 0;
  tick++;
  const OwBoss *now = Reznor(), *b = &seen[(tick - lag) & 63];
  if (now) seen[tick & 63] = *now;
  else memset(&seen[tick & 63], 0, sizeof(OwBoss));
  if (!now || !b->kind || !now->px[OwZonePlayer(slot)]) return;
  int hub = now->body[0].x >> 4, x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8 - OriginX(now), feet = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32 - OriginY(now);
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag) != 0, big = *SmwPlayerCtxByte(slot, &player_current_power_up) != 0;
  int vy = (int8)*SmwPlayerCtxByte(slot, &player_yspeed), head = big ? 26 : 14, reach = OwItem(OwInvSelectedItem(&g_ow.inv[slot]))->tool.reach;
  air_for = air ? air_for + 1 : 0;
  // The next place where someone's seat comes low enough over firm ground.
  int best = 999, to = hub + (b->step ? 16 * b->step + 14 : 0) * (x < hub ? -1 : 1), seat = -1;
  for (int i = 0; i < kReznors; i++) {
    if (!(now->spots >> i & 1)) continue;
    for (int soon = 0; soon < 420 && soon < best; soon += 4) {
      int px, py;
      OwReznorPlatform(b, i, -soon, &px, &py);
      int rise = -(py + kReznorDeep) - head, at = px;
      if (blade) at = px + (x < px ? -1 : 1) * (22 + reach / 2);
      for (int d = 0; d < 26 && !Floor(now, at); d += 2)
        at = Floor(now, px + d) ? px + d : Floor(now, px - d) ? px - d : at;
      if (rise > 46 || !Floor(now, at) || (!blade && abs(at - px) > 24) || abs(at - x) > soon * 2 + 12) continue;
      if (rise / 4 + 2 > soon + 4) continue;
      best = soon, to = at, seat = i;
    }
  }
  bool jump = false;
  if (seat >= 0) {
    int px, py;
    OwReznorPlatform(b, seat, -best, &px, &py);
    int rise = -(py + kReznorDeep) - head;
    if (blade) {
      jump = best <= 4 && abs(x - to) < 10;
      if (jump && !air) swing = 5;
    } else {
      jump = best <= rise / 4 + 5 && abs(x - to) < 10;
    }
    if (!Floor(now, to + (to < hub ? 10 : -10)) && abs(x - to) < 4) to = x;
  }
  // Without firm ground: from the pier onto an empty seat, and from there straight up at whoever comes over it.
  static int leap = -1;
  int on = -1, beside = (now->spots << 1 | now->spots >> 3 | now->spots >> 1 | now->spots << 3) & 15 & ~now->spots;  // Empty, next to one who is left.
  for (int i = 0; i < kReznors && !air; i++) {
    int px, py;
    OwReznorPlatform(now, i, 0, &px, &py);
    if (!(now->spots >> i & 1) && abs(px - x) < 24 && abs(py - feet) < 6) on = i;
  }
  if (!air) leap = -1;
  if (on >= 0 && !(beside >> on & 1)) {  // Nobody comes over this one.
    to = x < hub ? 0 : 2 * hub, jump = tick & 8;
  } else if (on >= 0) {
    int px, py;
    OwReznorPlatform(now, on, 0, &to, &py);
    jump = false;
    for (int i = 0; i < kReznors; i++) {
      OwReznorPlatform(now, i, -8, &px, &py);
      int rise = feet - head - (py + kReznorDeep);
      if (now->spots >> i & 1 && abs(px - to) < 12 && rise > 8 && rise < 46) jump = true, leap = on;
    }
  } else if (!air && seat < 0 && b->step > 2) {
    to = x < hub ? 42 : 2 * hub - 42;
    for (int i = 0; i < kReznors; i++) {
      int px, py;
      OwReznorPlatform(b, i, -34, &px, &py);
      if (beside >> i & 1 && abs(x - to) < 5 && feet - py < 56 && feet - py > 30 && abs(px - x) < 74) jump = true, leap = i;
    }
  }
  if (air && leap >= 0) {
    int py;
    jump = vy < 0;
    OwReznorPlatform(now, leap, 0, &to, &py);
  } else if (air && vy < 0) {
    jump = true;
    if (!blade && seat >= 0) OwReznorPlatform(b, seat, 0, &to, &best);
  } else if (air) {  // Down to firm ground, or to an empty seat.
    int d = 0;
    while (d < 60 && !Floor(now, x + d) && !Floor(now, x - d)) d += 2;
    to = Floor(now, x + d) ? x + d + (d ? 6 : 0) : x - d - 6;
  } else if (on < 0 && leap < 0) {  // Out of the way of a ball.
    for (int i = 0; i < kReznors; i++) {
      OwBoss later = *b;
      int px, py;
      for (int soon = 0; later.shot[i].life && soon < 28; soon += 4) {
        later.shot[i].life = IntMin(255, b->shot[i].life + soon);
        OwReznorBall(&later, i, &px, &py);
        if (abs(px - x) < 15 && py > feet - head - 6 && py < feet + 4) {
          int away = px + b->shot[i].vx >= x ? -30 : 30;
          if (!Floor(now, x + away)) away = -away;
          if (Floor(now, x + away)) to = x + away, jump = false;
        }
      }
    }
  }
  if (feet > 0 && !air) {  // On the low step behind the pier.
    to = hub, jump = tick & 16;
  }
  if (to < x - 2) *pad |= kLeft;
  if (to > x + 2) *pad |= kRight;
  if (abs(to - x) > 40) *pad |= 2;
  if (jump) *pad |= kJump;
  if (!air && tick % 24 == 0) *pad &= ~kJump;  // SMW wants a fresh press.
  if (blade && swing && !--swing) {
    int px, py;
    *pad &= ~(kLeft | kRight);
    if (seat >= 0) OwReznorPlatform(b, seat, 0, &px, &py), *pad |= px < x ? kLeft : kRight;
    *pad |= kPadBreak;
  }
}
