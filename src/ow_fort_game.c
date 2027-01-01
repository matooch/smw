// Strongholds in the running game (ticket 082). Includes game headers, so the Makefile keeps it out of the unit tests.
//
// Everyone's place is noted by their own zone; the shared rules (OwFortTick) run once a round, in the primary zone. Each
// room in use has one host zone, that of its first player: it has the enemies, moves the push blocks and writes the
// tiles. The other zones get those from the edit journal.
#include <stdio.h>
#include <stdlib.h>
#include "ow_fort_game.h"
#include "ow_aim.h"
#include "ow_arena.h"
#include "ow_boss.h"
#include "ow_edit.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_use.h"
#include "ow_save.h"
#include "ow_saveio.h"
#include "ow_spawn.h"
#include "ow_world.h"
#include "ow_zones.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kCrushDamage = 10 };  // BALANCE 2, a Thwomp's.
enum { kLavaDamage = 4, kLavaDeep = 6 };  // BOSSES 1.4. How deep the feet are in it before it hurts.

static bool Log(void) {
  static int on = -1;
  if (on < 0)
    on = getenv("SMW_OW_LOG") != NULL;
  return on;
}

static int Players(void) { return g_simultaneous_coop ? g_simultaneous_players : 1; }
static int Slots(void) { return g_simultaneous_coop ? OwZoneSlots() : 1; }

// Where the player in this slot is. The dead keep the place they died in.
static void Locate(int slot, OwFortMan *m) {
  m->alive = SmwCoopPlayerAlive(slot) && *SmwPlayerCtxByte(slot, &player_current_state) != 9;
  if (!m->alive)
    return;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), y = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos);
  bool rides = *SmwPlayerCtxByte(slot, &player_riding_yoshi_flag);
  y += rides ? 16 : 0;  // The feet that count are Yoshi's.
  int sx, sy, f = OwFortAt(g_ow.seed, g_ow.window_x0 + ((x + 8) >> 4), g_ow.window_y0 + ((y + 24) >> 4), &sx, &sy);
  *m = (OwFortMan){.alive = 1};
  if (f && OwFortRoomAt(f - 1, sx, sy) >= 0) {
    const OwFortSite *s = OwFortSiteAt(g_ow.seed, f - 1);
    m->fort = f, m->room = OwFortRoomAt(f - 1, sx, sy);
    m->big = rides || *SmwPlayerCtxByte(slot, &player_current_power_up);
    m->x = (g_ow.window_x0 - s->x) * 16 + x, m->y = (g_ow.window_y0 - s->y) * 16 + y;
  }
}

static OwFortMan *Note(int slot) {
  OwFortMan *m = &g_ow.forts.man[OwZonePlayer(slot)];
  Locate(slot, m);
  return m;
}

// A living player, or an enemy of this zone, is in the sheet cell. A push block that a raft lifts comes two pixels into the feet on it.
// shortcut: enemies count only in the room's host zone; that matters if ever two zones show one room with enemies.
static bool BodyIn(int f, int sx, int sy) {
  for (int p = 0; p < Players(); p++) {
    const OwFortMan *m = &g_ow.forts.man[p];
    if (m->alive && m->fort == f + 1 && OwBodyOverlapsTile(m->x, m->y - 2, m->big, sx, sy))
      return true;
  }
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  int x = (s->x + sx - g_ow.window_x0) * 16, y = (s->y + sy - g_ow.window_y0) * 16;
  for (int k = 0; k < 12; k++)
    if (spr_current_status[k] >= 8 && OwEnemyBySprite(spr_spriteid[k]) && !OwGhost(spr_spriteid[k]) && abs(GetSprXPos(k) - x) < 14 && abs(GetSprYPos(k) - y) < 16)
      return true;
  return false;
}

// Someone rests on the plate in the sheet cell: a player's feet, or an enemy that is no heap of bones.
static bool Rests(int f, int sx, int sy) {
  for (int p = 0; p < Players(); p++) {
    const OwFortMan *m = &g_ow.forts.man[p];
    if (m->alive && m->fort == f + 1 && m->x + 13 >= sx * 16 && m->x + 2 < sx * 16 + 16 && abs(m->y + 32 - (sy + 1) * 16) <= 4)
      return true;
  }
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  int x = (s->x + sx - g_ow.window_x0) * 16, y = (s->y + sy - g_ow.window_y0) * 16;
  for (int k = 0; k < 12; k++)
    if (spr_current_status[k] == 8 && OwEnemyBySprite(spr_spriteid[k]) && !(spr_spriteid[k] == kOwSprDryBones && spr_table1534[k]) &&
        abs(GetSprXPos(k) - x) < 12 && abs(GetSprYPos(k) - y) <= 4)
      return true;
  return false;
}

// Starts the boss of the room `den`, whose lantern room is the one before it. Nothing happens once he is beaten, or while a
// fight is on.
static bool StartBoss(int f, const OwFortRoom *den, int stronghold) {
  bool away = stronghold == kOwBowser || OwFortArenaGate(f, den - OwFortDefAt(f)->room + 1);  // `den` is the lantern room itself: he is not in the keep.
  const OwFortDef *d = OwFortDefAt(f);
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  const OwFortRoom *lobby = away ? den : den - 1;
  int in = 0, out = 0, lantern = 0;
  for (int i = lobby->first; i < den->first + den->count; i++) {
    if (d->parts[i].kind == kFortGate)
      *(i < den->first || away ? &in : &out) = d->parts[i].x;
    if (d->parts[i].kind == kFortLantern)
      lantern = d->parts[i].x;
  }
  OwArena arena = {
    s->x + den->x + 1, s->x + den->x + den->w - 2, s->x + in, s->x + out, s->x + lobby->x + 1, s->x + in - 1,
    s->x + lantern, s->y + den->y + den->h - 1, den->h - 2,
  };
  if (away) {
    arena.x0 = arena.x1 = arena.gate_out = arena.gate_in;
    arena.lobby_x1 = s->x + lobby->x + lobby->w - 1;
  }
  return OwBossStart(stronghold == kOwBowser ? kOwBossBowser : d->number, stronghold, &arena);  // Boss kinds are numbered like the strongholds.
}

static bool BossGate(int f, const OwFortRoom *den) {
  int n = OwFortDefAt(f)->number;
  if (OwStoryBossBeaten(n) || !OwFortHoused(f) || (n == kOwCastle && !OwStoryCastleOpen()))
    return false;
  return StartBoss(f, den, n);
}

// Brings the room's tiles to its state. Air comes at once; stone waits until nobody is in the cell.
static void Sync(OwFortUse *u) {
  int f = u->fort - 1;
  const OwFortRoom *r = &OwFortDefAt(f)->room[u->room - 1];
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  u->dirty = 0;
  // Nobody is shut in when the light goes out or on: as long as someone is in one of these cells, all of their kind wait.
  bool inside[2] = {false, false};
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &OwFortDefAt(f)->parts[i];
    if (p->kind == kFortShy || p->kind == kFortGhost)
      inside[p->kind == kFortGhost] |= BodyIn(f, p->x, p->y);
  }
  for (int y = r->y; y < r->y + r->h; y++)
    for (int x = r->x; x < r->x + r->w; x++) {
      int push;
      const OwFortPart *p = OwFortPartAt(&g_ow.forts, f, x, y, &push);
      if (p && p->kind == kFortGate)
        continue;  // The fight's, and OwFortBoot's.
      int want = OwReznorHole(x, y) && f == kFortCastle ? kMatAir : OwFortTile(&g_ow.forts, f, x, y), now = OwTileAt(s->x + x, s->y + y - g_ow.window_y0);
      if (want == now || (want != kMatCastleStone && now != kMatCastleStone && now != kMatWater && now != kMatAir))
        continue;  // Torches and coins stay.
      if (want == kMatCastleStone && (BodyIn(f, x, y) || (p && p->kind == kFortShy && inside[0]) || (p && p->kind == kFortGhost && inside[1])))
        u->dirty = 1;
      else
        OwWriteCastleTile(s->x + x, s->y + y, want);
    }
}

static void ClearEnemies(int f, int room) {
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  for (int k = 0; k < 12; k++)
    if (spr_current_status[k] && OwEnemyBySprite(spr_spriteid[k]) &&
        OwFortRoomAt(f, g_ow.window_x0 + ((GetSprXPos(k) + 8) >> 4) - s->x, g_ow.window_y0 + ((GetSprYPos(k) + 8) >> 4) - s->y) == room)
      spr_current_status[k] = g_ow.spr_hp[k] = 0;
}

static void HostRoom(OwFortUse *u) {
  int f = u->fort - 1, room = u->room, enemy = 0, push = 0;
  const OwFortRoom *r = &OwFortDefAt(f)->room[room - 1];
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
  if (u->fresh) {
    u->fresh = 0;
    ClearEnemies(f, room);
    if (Log())
      printf("ow fort f%u room %d starts\n", g_ow.clock, room), fflush(stdout);
  }
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &OwFortDefAt(f)->parts[i];
    if (p->kind == kFortEnemy && !u->closing) {
      int row = s->y + p->y - g_ow.window_y0;
      if (u->enemies >> enemy & 1 && (unsigned)row < kOwWindowH && OwSpawnEnemy(p->a, (s->x + p->x - g_ow.window_x0) * 16, row * 16))
        u->enemies &= ~(1u << enemy);
      enemy++;
    } else if (OwFortFalls(p)) {
      const uint8_t *at = u->push[push];
      if (!(g_ow.clock & 3) && OwFortMove(&g_ow.forts, f, room, push, 0, 1, BodyIn(f, at[0], at[1] + 1)) && Log())
        printf("ow fort f%u room %d block %d fell to %d,%d\n", g_ow.clock, room, push, at[0], at[1]), fflush(stdout);
      push++;
    }
  }
  OwFortFlow(&g_ow.forts, f, room, BodyIn);
  if (OwFortWeigh(&g_ow.forts, f, room, Rests)) {
    io_sound_ch1 = 11;
    if (Log())
      printf("ow fort f%u room %d plates, channels %x\n", g_ow.clock, room, u->channels), fflush(stdout);
  }
  const OwFortPart *guard = OwFortGuardOf(f, room);
  if (guard)
    u->dirty = 1;  // His bridge breaks, and comes back.
  if (guard && g_ow.story.minis & kOwMiniReznor)
    u->channels |= 1u << guard->channel;
  for (int i = r->first; i < r->first + r->count; i++)
    if (OwFortHost(OwFortDefAt(f)->parts[i].kind) && OwStoryBossBeaten(OwFortDefAt(f)->number) && !(u->channels >> OwFortDefAt(f)->parts[i].channel & 1))
      u->channels |= 1u << OwFortDefAt(f)->parts[i].channel, u->dirty = 1;
  if (u->dirty)
    Sync(u);
}

// The bridge of a cloud jar holds whoever comes down on it, as a raft does.
static void Bridge(int slot) {
  uint16 *y = (uint16 *)SmwPlayerCtxByte(slot, &player_ypos);
  uint8 *yspeed = SmwPlayerCtxByte(slot, &player_yspeed);
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), feet = (int16)*y + 32 + (*SmwPlayerCtxByte(slot, &player_riding_yoshi_flag) ? 16 : 0);
  if ((int8)*yspeed < 0 || *SmwPlayerCtxByte(slot, &player_climbing_flag) || *SmwPlayerCtxByte(slot, &player_current_state))
    return;
  for (int i = 0; i < kOwPlayers; i++) {
    const OwJar *j = &g_ow.jars[i];
    int left = (j->x - g_ow.window_x0) * 16, top = (j->y - g_ow.window_y0) * 16;
    if (j->until <= g_ow.clock || x + 11 < left || x + 4 >= left + j->n * 16 || feet < top - 2 || feet >= top + 8)
      continue;
    *y += top + 1 - feet;
    *yspeed = 16;
    *SmwPlayerCtxByte(slot, &misc_player_on_solid_sprite) = 1;
    return;
  }
}

// The top of the lava the player's feet are in, or have just met, in window pixels; -1 without. The tilting rooms take back whoever falls.
static int LavaUnder(int slot, const OwFortMan *m, int *feet) {
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos), y = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos), top = -1;
  *feet = y + 32 + (*SmwPlayerCtxByte(slot, &player_riding_yoshi_flag) ? 16 : 0);
  if (g_ow.arena) {
    top = OwArenaLava() ? OwArenaLava() : -1;
  } else if (m->fort && m->room) {
    int level = OwFortLava(&g_ow.forts, m->fort - 1, m->room, (m->x + 8) >> 4);
    bool floor = m->y + 32 <= level && OwFortCell(&g_ow.forts, m->fort - 1, (m->x + 8) >> 4, (m->y + 32) >> 4);  // Level with it.
    top = level == kFortDry || floor ? -1 : level + *feet - 32 - m->y;
  } else if (OwWorldOn()) {
    int col = g_ow.window_x0 + ((x + 8) >> 4), row = *feet >> 4;
    if (row > 0 && row < kOwWindowH && OwTileAt(col, row) == kOwLava) {
      while (row > 0 && OwTileAt(col, row - 1) == kOwLava) row--;
      top = OwPassable(OwTileAt(col, row - 1)) ? row * 16 : -1;
    }
  }
  return top >= 0 && *feet >= top - 2 ? top : -1;
}

bool OwOnLava(int slot) {
  int feet;
  return LavaUnder(slot, &g_ow.forts.man[OwZonePlayer(slot)], &feet) >= 0;
}

// Ticket 087f: lava carries whoever wears an ember cloak, as a raft does, and brings them up if they are in it.
static void Ember(int slot, OwFortMan *m) {
  uint8 *yspeed = SmwPlayerCtxByte(slot, &player_yspeed);
  if (!m->alive || *SmwPlayerCtxByte(slot, &player_current_state) || !OwWears(&g_ow.inv[slot], kOwItemEmberCloak))
    return;
  int feet, top = LavaUnder(slot, m, &feet);
  if (top < 0)
    return;
  if (feet >= top + 8) {
    *yspeed = (uint8)-40;
  } else if ((int8)*yspeed >= 0) {
    *(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) += top + 1 - feet;
    m->y += top + 1 - feet;
    *yspeed = 16;
    *SmwPlayerCtxByte(slot, &misc_player_on_solid_sprite) = 1;
  }
}

// A raft carries whoever comes down on it, as the game's own platforms do. Swimmers pass through it from below.
static void Ride(int slot, OwFortMan *m) {
  int dx = 0, top = OwFortRaftUnder(&g_ow.forts, m->fort - 1, m->room, m->x, m->y + 32, &dx);
  uint8 *yspeed = SmwPlayerCtxByte(slot, &player_yspeed);
  if (top < 0 || (int8)*yspeed < 0)
    return;
  *(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) += top - 31 - m->y;
  m->y = top - 31;
  // A lift slips along under someone who meets a wall.
  for (int y = m->y + (m->big ? 6 : 20); dx && y < m->y + 32; y += 8)
    if (OwFortCell(&g_ow.forts, m->fort - 1, (m->x + dx + (dx > 0 ? 13 : 2)) >> 4, y >> 4))
      dx = 0;
  *(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) += dx;
  m->x += dx;
  *yspeed = 16;
  *SmwPlayerCtxByte(slot, &misc_player_on_solid_sprite) = 1;
}

// The zone that runs the room: its lowest player's, or the primary zone when it is empty.
static bool Host(const OwFortUse *u) {
  for (int p = 0; p < Players(); p++) {
    const OwFortMan *m = &g_ow.forts.man[p];
    if (!m->alive || m->fort != u->fort || m->room != u->room)
      continue;
    for (int slot = 0; slot < Slots(); slot++)
      if (OwZonePlayer(slot) == p)
        return true;
    return false;
  }
  return OwPrimaryZone();
}

int OwFortGateTime(void) {
  for (int i = 0; i < kOwBossSlots; i++)
    if (g_ow.bosses[i].kind == kOwBossLarry && g_ow.bosses[i].state == kBossCountdown)
      return g_ow.bosses[i].timer;
  return 0;
}

// Column x can carry half the pipe: natural ground at row y that nobody has touched, and air over it.
static bool PipeFits(int x, int y) {
  int left;
  if (OwVillageSite(g_ow.seed, x, &left) || !OwWellClear(x) || OwWellHere(x))
    return false;
  for (int j = 0; j <= kCastlePipeHigh; j++) {
    int tile = OwWorldTile(&g_ow.edits, g_ow.seed, x, y - j);
    if (OwFortShaft(g_ow.seed, x, y - j) || (j ? tile != kMatAir : tile < kMatGrass || tile > kMatIce))
      return false;
  }
  return true;
}

// The travel pipe's left column: the first level place beside the first village. Chosen once a world.
static int PipeSpot(void) {
  OwVillage v = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16));
  for (int d = 6; d < 4000; d++) {  // Left of it first: the castle's apron is there.
    int x = d & 1 ? v.right + d / 2 : v.left - d / 2, y = OwSurface2(g_ow.seed, x);
    if (x && y == OwSurface2(g_ow.seed, x + 1) && PipeFits(x, y) && PipeFits(x + 1, y))
      return x;
  }
  return v.left - 3;  // Nobody builds over that much.
}

// What the great gate does for everyone, wherever they are.
static void Castle(void) {
  OwStory *s = &g_ow.story;
  if (OwPrimaryZone() && s->castle_open && !s->pipe_x) {
    s->pipe_x = PipeSpot();
    if (Log())
      printf("ow castle f%u the travel pipe rises at %d\n", g_ow.clock, s->pipe_x), fflush(stdout);
  }
  if (s->last_key == kOwCastle && g_ow.clock - s->key_clock < 4)  // BOSSES 4: full HP for everyone.
    for (int slot = 0; slot < Slots(); slot++)
      if (SmwCoopPlayerAlive(slot) && g_ow.hp[slot].hp)
        OwHpFill(&g_ow.hp[slot]);
  int t = OwFortGateTime();
  if (!t || g_ow.arena || g_ow.forts.man[OwZonePlayer(0)].fort != kFortCastle + 1)
    return;
  if (t >= kGateFirst && (t - kGateFirst) % kGateTurn == 0 && t < kGateFirst + kOwKeyCount * kGateTurn)
    io_sound_ch1 = 11;
  if (t == kGateFalls)
    io_sound_ch3 = 9, timer_shake_layer1 = 40;
}

static bool TakeReward(int slot, int player, int number);

static void LightLantern(OwForts *s, const OwFortMan *m) {
  s->save[m->fort - 1].checkpoint = m->room;
  io_sound_ch1 = 5;
  if (Log())
    printf("ow fort f%u lantern of room %d lit\n", g_ow.clock, m->room), fflush(stdout);
}

void OwFortStep(void) {
  OwForts *s = &g_ow.forts;
  Castle();
  for (int slot = 0; slot < Slots(); slot++) {
    OwFortMan *m = Note(slot);
    if (m->alive && m->fort && m->room && s->rode[OwZonePlayer(slot)])
      m->room = s->rode[OwZonePlayer(slot)];  // Until OwFortBurn has sent them back.
    if (m->alive && m->fort && m->room)
      Ride(slot, m);
    else if (m->alive && OwWorldOn())
      Bridge(slot);
    OwReznorRide(slot);
    Ember(slot, m);
    if (g_ow.story.bowser_beaten && !g_ow.arena) TakeReward(slot, OwZonePlayer(slot), kOwBowser);  // He has no vault: it comes to everyone, as soon as the bag has room.
    if (!m->alive || !m->fort || !m->room || s->save[m->fort - 1].checkpoint >= m->room)
      continue;
    const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room - 1];
    for (int i = r->first; i < r->first + r->count; i++) {
      const OwFortPart *p = &OwFortDefAt(m->fort - 1)->parts[i];
      if (p->kind == kFortLantern && OwBodyOverlapsTile(m->x, m->y, m->big, p->x, p->y)) {  // Lit for the whole party.
        LightLantern(s, m);
      }
    }
  }
  if (OwPrimaryZone()) {
    uint16_t done[kFortMax];
    for (int f = 0; f < OwFortCount(); f++)
      done[f] = s->save[f].finished;
    unsigned near = OwFortTick(s, Players());
    for (int p = 0; p < Players(); p++) {
      const OwFortMan *m = &s->man[p];
      // Walking in counts as using the gate: it stands open, and the room behind it would be an empty one.
      if (m->alive && m->fort && m->room && OwFortBossRoom(m->fort - 1, m->room))
        BossGate(m->fort - 1, &OwFortDefAt(m->fort - 1)->room[m->room - 1]);
    }
    for (int f = 0; f < OwFortCount(); f++) {
      if (near >> f & 1)
        OwStoryFind(OwFortDefAt(f)->number);
      if (OwStoryBossBeaten(OwFortDefAt(f)->number))
        OwFortBossBeaten(s, f);
      if (done[f] != s->save[f].finished && Log())
        printf("ow fort f%u finished rooms %03x\n", g_ow.clock, s->save[f].finished), fflush(stdout);
    }
  }
  for (int i = 0; i < kFortUses; i++)
    if (s->use[i].fort && Host(&s->use[i]))
      HostRoom(&s->use[i]);
}

// ---- Players and parts. The player is loaded.

static void WarpToApron(int player, int f) {
  g_ow.forts.warp[player] = (OwFortWarp){f + 1, -4, OwFortDefAt(f)->entry};
}

static bool WarpToRoom(int player, int f, int room, int kind) {
  const OwFortRoom *r = &OwFortDefAt(f)->room[room - 1];
  for (int i = r->first; i < r->first + r->count; i++)
    if (OwFortDefAt(f)->parts[i].kind == kind) {
      g_ow.forts.warp[player] = (OwFortWarp){f + 1, OwFortDefAt(f)->parts[i].x, OwFortDefAt(f)->parts[i].y};
      return true;
    }
  return false;
}

static void Go(int player) {
  io_sound_ch1 = 4;  // The pipe sound.
  if (g_ow_zones)
    OwZoneReturnHome(player);
  else
    OwReturnHome(player);
}

// To the lantern before his den. No key for this fight.
bool OwFortBoss(int player, int f) {
  for (int room = 2; room <= OwFortDefAt(f)->rooms; room++)
    if (OwFortBossRoom(f, room) && WarpToRoom(player, f, room - 1, kFortLantern)) {
      if (!StartBoss(f, &OwFortDefAt(f)->room[room - 1], 0)) {
        g_ow.forts.warp[player] = (OwFortWarp){0};
        return false;
      }
      Go(player);
      return true;
    }
  return false;
}

unsigned OwLastLantern(int *x, int *feet) {
  const OwFortDef *d = OwFortDefAt(kFortCastle);
  unsigned players = 0;
  for (int s = 0; s < (g_simultaneous_coop ? OwZoneSlots() : 1) && !g_ow.arena; s++) {
    const OwFortMan *m = &g_ow.forts.man[OwZonePlayer(s)];
    players |= (m->alive && m->fort == kFortCastle + 1 && m->room == d->rooms) << OwZonePlayer(s);
  }
  if (!players) return 0;
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, kFortCastle);
  const OwFortPart *gate = OwFortGateOf(kFortCastle, d->rooms);
  *x = (s->x + gate->x - 3 - g_ow.window_x0) * 16 + 8, *feet = (s->y + gate->y + 1 - g_ow.window_y0) * 16;
  return players;
}

// Ticket 269: once a day the boss of a beaten stronghold comes when he is called from its vault. All who are there go with the caller.
int OwFortRematch(int f) {  // 0: not now. 1: he would come. 2: he was beaten again today.
  int n = OwFortDefAt(f)->number;
  return n > kOwKeyCount || !OwStoryBossBeaten(n) || !OwFortHoused(f) ? 0 : g_ow.story.won_day[n] == OwStoryToday(g_ow.clock) ? 2 : 1;
}

static bool CallBoss(int f) {
  const OwFortDef *d = OwFortDefAt(f);
  bool keep = OwFortBossRoom(f, d->rooms - 1);  // His den is here: the lantern is one room further on.
  if (OwFortRematch(f) != 1 || !StartBoss(f, &d->room[d->rooms - 2], d->number)) return false;
  for (int p = 0; p < Players(); p++) {
    const OwFortMan *m = &g_ow.forts.man[p];
    if (m->alive && m->fort == f + 1 && m->room == d->rooms && WarpToRoom(p, f, d->rooms - 1 - keep, kFortLantern)) Go(p);
  }
  if (Log())
    printf("ow fort f%u calls boss %d again\n", g_ow.clock, d->number), fflush(stdout);
  return true;
}

// Reznor's fight begins by itself in his room of the castle. False once he is beaten.
bool OwFortReznor(int player) {
  for (int room = 1; room <= OwFortDefAt(kFortCastle)->rooms; room++)
    if (OwFortGuardOf(kFortCastle, room) && !(g_ow.story.minis & kOwMiniReznor) && !OwFortDone(&g_ow.forts, kFortCastle, room) &&
        WarpToRoom(player, kFortCastle, room, kFortStart)) {
      Go(player);
      return true;
    }
  return false;
}

// Big Boo's too, in his hall: to the lantern of the first house where he is not beaten yet.
bool OwFortBigBoo(int player) {
  for (int f = kFortHouse; f < kFortHouse + kOwHouses; f++)
    if (!OwStoryBossBeaten(OwFortDefAt(f)->number) && WarpToRoom(player, f, OwFortDefAt(f)->rooms - 2, kFortLantern)) {
      Go(player);
      return true;
    }
  return false;
}

// The travel pipe between the first village and the castle's apron.
static bool Travel(int slot, int player, const OwFortMan *m) {
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, kFortCastle);
  const OwActs *a = &g_ow.acts[slot];
  int left = g_ow.story.pipe_x, floor = OwSurface2(g_ow.seed, left), feet = g_ow.window_y0 * 16 + (int16)player_ypos + (player_riding_yoshi_flag ? 48 : 32);
  bool below = m->fort == kFortCastle + 1 && !m->room;
  if (!left || player_in_air_flag || (m->fort && !below))
    return false;
  int x = below ? s->x + kFortCastlePipe : left, row = below ? s->y + OwFortDefAt(kFortCastle)->entry + 1 : floor;
  if (abs((x - g_ow.window_x0) * 16 + 8 - (int16)player_xpos) > 20 || abs(feet - row * 16) > 16 ||
      (a->aimed == kOwAimPointer && ((unsigned)(a->wx - x) >= 2 || (unsigned)(row - 1 - a->wy) >= kCastlePipeHigh)))
    return false;
  if (!below && OwWellBlocked(g_ow.bosses, &g_ow.raids, g_ow.clock)) {
    io_sound_ch3 = 42;  // Nobody leaves the others alone with a raid, as with the wells.
    return true;
  }
  g_ow.forts.warp[player] = below ? (OwFortWarp){kFortCastle + 1, left - s->x, floor - 1 - s->y}
                                  : (OwFortWarp){kFortCastle + 1, kFortCastlePipe + 1, OwFortDefAt(kFortCastle)->entry};
  if (Log())
    printf("ow castle f%u p%d takes the pipe %s\n", g_ow.clock, player, below ? "up" : "down"), fflush(stdout);
  Go(player);
  return true;
}

// The boss's reward, once for each player: into the bag, or worn at once if there is a free place for it.
static bool TakeReward(int slot, int player, int number) {
  static const uint8_t kReward[kOwLookout + kOwSides] = {[kOwLookout] = kOwItemSwiftShoes, [1] = kOwItemHeavyBoots, [2] = kOwItemBounceCap, [3] = kOwItemTideCharm, [4] = kOwItemCloudJar, [5] = kOwItemGhostLamp, [6] = kOwItemWideGlove, [7] = kOwItemEmberCloak, [kOwCastle] = kOwItemLastLight, [kOwBowser] = kOwItemTrowel,
    [kOwHouse] = kOwItemLantern, [kOwHouse + 1] = kOwItemSwiftShoes, [kOwHouse + 2] = kOwItemMinerCharm};  // BALANCE 6. The fourth and fifth houses (tickets 244, 245) give a life heart alone.
  uint32_t *taken = &g_ow.story.rewards[player];
  if ((!kReward[number] && !OwIsHouse(number) && !OwIsSide(number)) || !OwStoryBossBeaten(number) || *taken & OwStoryReward(number))
    return false;
  OwInv v = g_ow.inv[slot];  // Ticket 219: the reward and, from houses and the seven strongholds, a life heart: both or neither.
  // The bars and any missing shoes must all fit before claiming the reward.
  bool shoes = OwWears(&v, kOwItemSwiftShoes) || OwInvCount(&v, kOwItemSwiftShoes);
  enum { kSilverBar = 34, kGoldBar = 35, kPearl = 97, kCloud = 98 };
  static const uint8_t kGoods[kOwSides][4] = {{kSilverBar, 2}, {kGoldBar, 3, kCloud, 8}, {kSilverBar, 3, kPearl, 2}};  // BALANCE: of the tier.
  for (int i = 0; OwIsSide(number) && i < 4; i += 2)
    for (int n = kGoods[number - kOwLookout][i + 1]; n; n--)
      if (!OwInvAdd(&v, kGoods[number - kOwLookout][i])) return false;
  if ((kReward[number] && !(number == kOwLookout && shoes) && !(OwItem(kReward[number])->kind == kKindAccessory ? OwInvWear : OwInvAdd)(&v, kReward[number])) ||
      ((number <= 7 || OwIsHouse(number)) && !OwInvAdd(&v, kOwItemLifeHeart)))
    return false;
  g_ow.inv[slot] = v;
  *taken |= OwStoryReward(number);
  io_sound_ch1 = 15;
  if (Log())
    printf("ow fort f%u p%d takes the reward, item %d, life hearts %d\n", g_ow.clock, player, kReward[number], OwInvCount(&v, kOwItemLifeHeart)), fflush(stdout);
  return true;
}

void OwFortTargets(int slot, OwSearch *q) {
  const OwForts *s = &g_ow.forts;
  int player = OwZonePlayer(slot);
  OwFortMan man = {0};
  Locate(slot, &man);
  int f = man.fort - 1, room = man.room;
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag);
  if (!man.alive) return;
  if (g_ow.story.pipe_x && !air && (f < 0 || (f == kFortCastle && !room))) {
    const OwFortSite *castle = OwFortSiteAt(g_ow.seed, kFortCastle);
    int x = f < 0 ? g_ow.story.pipe_x : castle->x + kFortCastlePipe;
    int y = f < 0 ? OwSurface2(g_ow.seed, x) : castle->y + OwFortDefAt(f)->entry + 1;
    if (abs(x * 16 + 16 - q->x) <= 20 && abs(q->feet - y * 16) <= 16)
      OwConsider(q, (OwUse){kUseTravel, x, y - kCastlePipeHigh, 2, kCastlePipeHigh});
  }
  if (f < 0 || s->rode[player]) return;
  const OwFortSite *site = OwFortSiteAt(g_ow.seed, f);
  const OwFortDef *d = OwFortDefAt(f);
  if (!room) {
    if (abs(man.x + 32) <= 20 && s->save[f].checkpoint)
      OwConsider(q, (OwUse){kUseReturn, site->x - 2, site->y + d->entry - 1, 1, 2});
    return;
  }
  const OwFortRoom *r = &d->room[room - 1];
  const OwFortUse *u = OwFortUseOf(s, f, room);
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &d->parts[i];
    int x = p->x, y = p->y, push;
    if (p->kind == kFortChest && OwFortFalls(p) && u)
      x = u->push[0][0], y = u->push[0][1];
    int dx = abs(x * 16 - man.x), dy = man.y + 32 - y * 16;
    int wide = f == kFortCastle && p->kind == kFortGate ? 3 : 0;
    bool toggle = p->kind == kFortSwitch || p->kind == kFortLamp || p->kind == kFortPortrait;
    if (dx > 24 + 16 * wide || (toggle ? dy < 0 || dy > 36 : dy < -12 || dy > 24)) continue;
    if (OwFortPartAt(s, f, x, y, &push) != p) continue;
    int h = 1;
    bool locked = false;
    switch (p->kind) {
    case kFortPortrait:
      if (dx > 12) continue;
      break;
    case kFortLamp: case kFortSwitch:
      if (!OwFortCanToggle(s, f, room, p)) continue;
      break;
    case kFortLock:
      if (!OwFortPartSolid(s, f, room, p)) continue;
      locked = s->key[player] != f + 1;
      h = 2;
      break;
    case kFortHatch: case kFortOrder:
      if (dx > 12 || air || s->slip[player].wait) continue;
      if (p->kind == kFortHatch && !p->channel && !p->c && OwFortLit(s, f, room, x, y)) continue;
      h = 2;
      break;
    case kFortGate: h = 2 + 2 * wide; break;
    case kFortBell: break;
    case kFortExit: case kFortPipe:
      if (dx > 12) continue;
      h = p->kind == kFortExit ? 2 : 1;
      break;
    case kFortLantern:
      if (s->save[f].checkpoint >= room) continue;
      break;
    case kFortChest:
      if (p->a == kFortChestKey ? !OwFortKeyThere(s, f, room) :
          p->a == kFortChestSupply ? s->save[f].chests[player] >> p->b & 1 :
          !OwStoryBossBeaten(d->number) || (g_ow.story.rewards[player] & OwStoryReward(d->number))) continue;
      break;
    default: continue;
    }
    OwConsider(q, (OwUse){kUseFort, site->x + x - wide, site->y + y + 1 - h, 1 + 2 * wide, h, i, locked});
  }
}

bool OwFortInteract(int slot, uint8_t press, int part) {
  OwForts *s = &g_ow.forts;
  const OwFortMan *m = Note(slot);
  const OwActs *a = &g_ow.acts[slot];
  int player = OwZonePlayer(slot), f = m->fort - 1;
  if (part < 0 && press & kOwActPlace && Travel(slot, player, m))
    return true;
  if (f < 0 || s->rode[player])  // Nobody plays a room from its lava.
    return false;
  const OwFortSite *site = OwFortSiteAt(g_ow.seed, f);
  if (!m->room) {  // The door on the apron: the short way to the lantern once it is lit.
    if (!(press & kOwActPlace) || abs(m->x + 2 * 16) > 20 || !s->save[f].checkpoint ||
        !(WarpToRoom(player, f, s->save[f].checkpoint, kFortExit) || WarpToRoom(player, f, s->save[f].checkpoint, kFortLantern)))
      return false;
    Go(player);
    return true;
  }
  const OwFortRoom *r = &OwFortDefAt(f)->room[m->room - 1];
  for (int i = r->first; i < r->first + r->count; i++) {
    if (part >= 0 && part != i) continue;
    const OwFortPart *p = &OwFortDefAt(f)->parts[i];
    int x = p->x, y = p->y;  // dy: the feet under the part's top.
    // Parts keep their short reach (ticket 083); a pointer also has to be on the part.
    bool two = p->kind == kFortLock || p->kind == kFortGate || p->kind == kFortHatch || p->kind == kFortOrder;
    if (p->kind == kFortChest && OwFortFalls(p) && OwFortUseOf(s, f, m->room)) {  // Wherever it has fallen to.
      const uint8_t *at = OwFortUseOf(s, f, m->room)->push[0];
      x = at[0], y = at[1];
    }
    int dx = x * 16 - m->x, dy = m->y + 32 - y * 16;
    int wide = f == kFortCastle && p->kind == kFortGate ? 3 : 0;  // The great gate, and how far its picture goes to either side.
    if (abs(dx) > 24 + 16 * wide || (part < 0 && a->aimed == kOwAimPointer && (abs(a->wx - site->x - x) > wide || a->wy > site->y + y || a->wy < site->y + y - (two || p->kind == kFortExit) - 2 * wide)))
      continue;
    if (p->kind == kFortPortrait && !p->a && abs(dx) <= 12 && dy >= 0 && dy <= 36) {
      io_sound_ch3 = 42;  // Only paint.
      return true;
    }
    if ((p->kind == kFortSwitch || p->kind == kFortLamp || (p->kind == kFortPortrait && abs(dx) <= 12)) && dy >= 0 && dy <= 36) {
      if (!OwFortToggle(s, f, m->room, p))
        continue;
      io_sound_ch1 = 11;
      if (Log())
        printf("ow fort f%u room %d switch %d, channels %x, torches %x\n", g_ow.clock, m->room, i, OwFortUseOf(s, f, m->room)->channels, s->save[f].locks), fflush(stdout);
      return true;
    }
    if (!(press & kOwActPlace) || dy < -12 || dy > 24)
      continue;
    if (p->kind == kFortLantern && s->save[f].checkpoint < m->room) {
      LightLantern(s, m);
      return true;
    }
    int to_x, to_y;
    if (two && abs(dx) <= 12 && !player_in_air_flag && !s->slip[player].wait && OwFortEnter(s, f, m->room, p, &to_x, &to_y)) {
      s->slip[player] = (OwFortSlip){kFortSlipFrames, to_x, to_y};
      blocks_xpos = player_xpos, blocks_ypos = player_ypos + 16;
      SpawnSmokePuff();
      io_sound_ch3 = 15;
      if (Log())
        printf("ow fort f%u room %d p%d door %d leads to %d,%d\n", g_ow.clock, m->room, player, i, to_x, to_y), fflush(stdout);
      return true;
    }
    if (p->kind == kFortLock && OwFortUnlock(s, f, m->room, p, player)) {
      io_sound_ch1 = 15;
      if (Log())
        printf("ow fort f%u room %d unlocked\n", g_ow.clock, m->room), fflush(stdout);
      return true;
    }
    if (p->kind == kFortChest && p->a == kFortChestKey && OwFortKeyThere(s, f, m->room)) {
      OwFortTakeKey(s, f, m->room, p, player);
      io_sound_ch1 = 15;
      if (Log())
        printf("ow fort f%u p%d has the key\n", g_ow.clock, player), fflush(stdout);
      return true;
    }
    // shortcut: a mushroom for each player, once. The worn mushroom and berries of the design are not in the game yet.
    if (p->kind == kFortChest && p->a == kFortChestSupply && !(s->save[f].chests[player] >> p->b & 1) &&
        OwInvAdd(&g_ow.inv[slot], kOwItemMushroom)) {
      if (OwIsHouse(OwFortDefAt(f)->number))  // What the house is full of. Without room for them there is still the mushroom.
        for (int i = 0; i < 3; i++) OwInvAdd(&g_ow.inv[slot], kOwItemWisp);
      s->save[f].chests[player] |= 1u << p->b;
      io_sound_ch1 = 15;
      return true;
    }
    if (p->kind == kFortChest && p->a == kFortChestReward && TakeReward(slot, player, OwFortDefAt(f)->number))
      return true;
    if (p->kind == kFortGate && m->room < OwFortDefAt(f)->rooms && OwFortBossRoom(f, m->room + 1) && BossGate(f, r + 1))
      return true;
    if (p->kind == kFortGate && OwFortArenaGate(f, m->room)) {
      if (OwStoryBossBeaten(OwFortDefAt(f)->number) && m->room < OwFortDefAt(f)->rooms && WarpToRoom(player, f, m->room + 1, kFortChest))
        Go(player);
      else if (!BossGate(f, r))
        io_sound_ch3 = 42;  // Nobody lives there yet, or the others are inside.
      return true;
    }
    if (p->kind == kFortGate && f == kFortCastle) {  // From section to section.
      if (m->room < OwFortDefAt(f)->rooms && WarpToRoom(player, f, m->room + 1, kFortStart))
        Go(player);
      else if (m->room < OwFortDefAt(f)->rooms || !g_ow.story.gate_open || (g_ow.story.bowser_beaten && OwBowserAway()) || !StartBoss(f, r, kOwBowser))  // The last one, to the roof.
        io_sound_ch3 = 42;
      return true;
    }
    if (p->kind == kFortBell) {
      if (!CallBoss(f)) {
        io_sound_ch3 = 42;
        if (Log())
          printf("ow fort f%u nobody answers the bell, %d\n", g_ow.clock, OwFortRematch(f)), fflush(stdout);
      }
      return true;
    }
    if ((p->kind == kFortExit || p->kind == kFortPipe) && abs(dx) <= 12) {  // In front of it: the boss's gate is two tiles on.
      WarpToApron(player, f);
      Go(player);
      return true;
    }
  }
  return false;
}

void OwFortPush(int slot) {
  const OwFortMan *m = Note(slot);
  const OwFortUse *u = m->fort && m->room ? OwFortUseOf(&g_ow.forts, m->fort - 1, m->room) : NULL;
  if (!u || g_ow.forts.rode[OwZonePlayer(slot)])
    return;
  const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room - 1];
  for (int i = r->first, n = 0; i < r->first + r->count; i++) {
    if (OwFortDefAt(m->fort - 1)->parts[i].kind != kFortPush)
      continue;
    int x = u->push[n][0], y = u->push[n][1], dx = x * 16 - m->x, dy = m->y + 32 - y * 16, dir = dx > 0 ? 1 : -1;
    if (abs(dx) <= 16 && dy >= 8 && dy <= 20 && (io_controller_hold1 & (dir > 0 ? 1 : 2)) &&
        OwFortMove(&g_ow.forts, m->fort - 1, m->room, n, dir, 0, BodyIn(m->fort - 1, x + dir, y)) && Log())
      printf("ow fort f%u room %d block %d pushed to %d,%d\n", g_ow.clock, m->room, n, x + dir, y), fflush(stdout);
    n++;
  }
}

// The height is that of any jump: 4 tiles, or 8 with jump held all the way.
void OwCapLaunch(void) {
  player_yspeed = -112;
  player_in_air_flag = 11;
  io_sound_ch3 = 8;  // The springboard's.
}

// Landing on a cap throws the player up.
void OwFortBounce(int slot) {
  const OwFortMan *m = Note(slot);
  if (!m->fort || !m->room || player_in_air_flag)
    return;
  int f = m->fort - 1, y = (m->y + 32) >> 4;
  if (!OwFortBounces(&g_ow.forts, f, (m->x + 4) >> 4, y) && !OwFortBounces(&g_ow.forts, f, (m->x + 11) >> 4, y))
    return;
  OwCapLaunch();
  if (Log())
    printf("ow fort f%u room %d bounce at %d,%d\n", g_ow.clock, m->room, (m->x + 8) >> 4, y), fflush(stdout);
}

bool OwFortLampAt(int x, int y) {
  int sx, sy, push, f = OwFortAt(g_ow.seed, x, y, &sx, &sy) - 1;
  const OwFortPart *p = f < 0 ? NULL : OwFortPartAt(&g_ow.forts, f, sx, sy, &push);
  int room = p && p->kind == kFortLamp ? OwFortRoomAt(f, sx, sy) : 0;
  return room && (OwFortDone(&g_ow.forts, f, room) || OwFortBurns(&g_ow.forts, f, room, p));
}

// The way through a hatch, and the Boos of a ring.
void OwFortHaunt(int slot) {
  int player = OwZonePlayer(slot);
  const OwFortMan *m = Note(slot);
  OwFortSlip *way = &g_ow.forts.slip[player];
  if (!m->alive || !m->fort || !m->room) {
    way->wait = 0;
    return;
  }
  if (way->wait) {
    player_xspeed = 0;
    if (!--way->wait) {
      g_ow.forts.warp[player] = (OwFortWarp){m->fort, way->x, way->y};
      Go(player);
      return;
    }
  }
  const OwFortRoom *r = &OwFortDefAt(m->fort - 1)->room[m->room - 1];
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &OwFortDefAt(m->fort - 1)->parts[i];
    for (int k = 0, x, y; p->kind == kFortRing && k < kFortRingSize; k++)
      if (OwFortRingBoo(&g_ow.forts, m->fort - 1, m->room, p, k, &x, &y) && abs(x - m->x - 8) < 12 && y > m->y + (m->big ? 2 : 10) && y < m->y + 38)
        OwPlayerHurt(OwContactDamage(0x37));
  }
}

static bool Fits(int f, int x, int y, int hat) {  // hat: from y down to the top of the head.
  for (int row = (y + hat) >> 4; row <= (y + 31) >> 4; row++)
    if (OwFortCell(&g_ow.forts, f, (x + 2) >> 4, row) || OwFortCell(&g_ow.forts, f, (x + 13) >> 4, row))
      return false;
  return true;
}

// Puts the loaded player beside the crusher whose left edge is given, where there is room: the nearest place, at most three cells off.
static void Aside(const OwFortMan *m, int left, int y, int hat) {
  int best = 999;
  for (int d = 0; d <= 48; d += 2)
    for (int side = 0; side < 2; side++) {
      int dx = (side ? left + 30 + d : left - 14 - d) - m->x;
      if (abs(dx) < abs(best) && Fits(m->fort - 1, m->x + dx, y, hat))
        best = dx;
    }
  if (best == 999)
    return;
  player_xpos += best, player_ypos += y - m->y;
  player_xspeed = 0;
}

// A crusher is solid on all sides. Whoever it catches on the ground gets hurt while it falls, and is put beside it at any time.
void OwFortCrush(int slot) {
  const OwFortMan *m = Note(slot);
  if (!m->alive || !m->fort || !m->room || player_current_state)
    return;
  int f = m->fort - 1;
  const OwFortRoom *r = &OwFortDefAt(f)->room[m->room - 1];
  for (int i = r->first; i < r->first + r->count; i++) {
    const OwFortPart *p = &OwFortDefAt(f)->parts[i];
    if (p->kind != kFortCrusher)
      continue;
    int hat = (!player_current_power_up || player_ducking_flag ? 20 : 6) - (player_riding_yoshi_flag ? 16 : 0);
    int act, left = p->x * 16, bottom = OwFortCrusherAt(&g_ow.forts, f, m->room, p, &act), top = bottom - 32, head = m->y + hat, feet = m->y + 32;
    if (act == kFortCrushFall && bottom == (p->b + 1) * 16 && abs(m->x - left) < 160)
      io_sound_ch3 = 9;
    if (m->x + 13 < left || m->x + 2 >= left + 32)
      continue;
    if (feet >= top - 2 && feet < top + 8) {  // On its way up it takes nobody into the ceiling.
      if (!Fits(f, m->x, m->y, hat))
        Aside(m, left, ((head >> 4) + 1) * 16 - hat, hat);
      continue;
    }
    if (head >= bottom || feet < top + 8)
      continue;
    int in = m->x + 14 - left, out = left + 32 - m->x - 2, y = bottom - hat;
    if (in <= 8 && Fits(f, m->x - in, m->y, hat)) {
      player_xpos -= in;
      if ((int8)player_xspeed > 0) player_xspeed = 0;
    } else if (out <= 8 && Fits(f, m->x + out, m->y, hat)) {
      player_xpos += out;
      if ((int8)player_xspeed < 0) player_xspeed = 0;
    } else if (Fits(f, m->x, y, hat)) {  // Against it from below, or taken down by it.
      player_ypos += y - m->y;
      player_yspeed = act == kFortCrushFall ? 64 : 0;
    } else {
      if (act == kFortCrushFall)
        OwPlayerHurt(kCrushDamage);
      if (Log() && act == kFortCrushFall)
        printf("ow fort f%u room %d crusher caught p%d at %d,%d\n", g_ow.clock, m->room, OwZonePlayer(slot), m->x, m->y), fflush(stdout);
      Aside(m, left, m->y, hat);
    }
    return;
  }
}

// Whose lava an ember cloak rides: true once they leave it, for solid ground or another room, or it takes them into a ceiling.
// So nobody is hurt or shut in, and nobody gets past the room, or opens it for others, without playing it.
static bool RideEnds(int slot, OwFortMan *m) {
  uint8_t *rode = &g_ow.forts.rode[OwZonePlayer(slot)];
  int f = m->fort - 1, feet, hat = (!player_current_power_up || player_ducking_flag ? 20 : 6) - (player_riding_yoshi_flag ? 16 : 0);
  int top = LavaUnder(slot, m, &feet);
  bool on = top >= 0;
  if (on && feet > top && OwWears(&g_ow.inv[slot], kOwItemEmberCloak))
    *rode = m->room;
  if (!*rode)
    return false;
  if (OwFortDone(&g_ow.forts, f, *rode)) {  // Someone else has played it meanwhile.
    *rode = 0;
    return false;
  }
  if (*rode == m->room && (on ? Fits(f, m->x, m->y, hat) || !Fits(f, m->x, m->y, 24) : player_in_air_flag))
    return false;
  m->room = *rode;  // Not in the next one, for the rules of the coming frame.
  *rode = 0;
  return true;
}

// Lava costs HP, takes the room's key, and sends its player back to where the room begins.
void OwFortBurn(int slot) {
  OwFortMan *m = Note(slot);
  int player = OwZonePlayer(slot), f = m->fort - 1;
  if (!m->alive || !m->fort || !m->room)
    g_ow.forts.rode[player] = 0;
  if (!m->alive || !m->fort || !m->room || player_current_state)
    return;
  bool back = RideEnds(slot, m);
  const OwFortRoom *r = &OwFortDefAt(f)->room[m->room - 1];
  const OwFortUse *u = r->rate ? OwFortUseOf(&g_ow.forts, f, m->room) : NULL;
  int left = u ? u->timer[r->water - 1] - kFortLavaRest : 0;
  if (left == r->rate * (r->off - r->on) - 1)
    io_sound_ch3 = 32;  // Wendy's tide.
  else if (left > 0 && left % r->rate == kFortLavaRise + 24)
    io_sound_ch3 = 35;  // The next row in a moment.
  if (!back && (OwWears(&g_ow.inv[slot], kOwItemEmberCloak) || m->y + 32 < OwFortLava(&g_ow.forts, f, m->room, (m->x + 8) >> 4) + kLavaDeep))
    return;
  g_ow.forts.rode[player] = 0;
  if (Log())
    printf("ow fort f%u room %d lava %s p%d at %d,%d\n", g_ow.clock, m->room, back ? "returned" : "caught", player, m->x, m->y), fflush(stdout);
  if (g_ow.forts.key[player] == f + 1 && r->start == kFortKeyColumn)
    g_ow.forts.key[player] = 0;
  if (WarpToRoom(player, f, m->room, kFortStart)) {
    player_xspeed = player_yspeed = 0;
    Go(player);
  }
  if (back)
    return;
  OwPlayerBurnt(kLavaDamage);  // Last: a death has a way back of its own.
  timer_player_hurt = IntMin(timer_player_hurt, 60);  // Long enough for the way back, too short to dive in again for nothing.
}

bool OwFortNoSprint(void) {
  const OwFortMan *m = &g_ow.forts.man[OwZonePlayer(SmwPlayerCtxLoaded())];
  return m->fort && m->room;
}

bool OwFortRespawn(int slot) {
  int player = OwZonePlayer(slot);
  const OwFortMan *m = &g_ow.forts.man[player];
  g_ow.forts.rode[player] = 0;
  if (!m->fort)
    return false;
  int f = m->fort - 1, lit = g_ow.forts.save[f].checkpoint;
  if (!lit || !WarpToRoom(player, f, lit, kFortLantern))
    WarpToApron(player, f);
  return true;
}

bool OwFortWarpCell(int player, int *x, int *floor) {
  OwFortWarp *w = &g_ow.forts.warp[player];
  if (!w->fort)
    return false;
  const OwFortSite *s = OwFortSiteAt(g_ow.seed, w->fort - 1);
  *x = s->x + w->x, *floor = s->y + w->y + 1;
  *w = (OwFortWarp){0};
  return true;
}

bool OwFortWall(int x, int y) {
  int sx, sy;
  return OwFortAt(g_ow.seed, x, y, &sx, &sy) && OwTileAt(x, y - g_ow.window_y0) != kOwTorch;
}

// Changed tiles in the box; a saved player there counts for many, and so does what a town has claimed.
static int EditsIn(int x0, int y0, int x1, int y1) {
  int n = 0;
  uint8_t tile;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++)
      n += OwStoreFind(&g_ow.edits, x, y, &tile);
  for (int i = 0; i < g_ow.towns.count; i++)
    if (g_ow.towns.site[i].x + kTownReach >= x0 && g_ow.towns.site[i].x - kTownReach <= x1 && g_ow.towns.site[i].y >= y0 - 48)  // Not what is deep under it.
      n += g_ow.towns.site[i].y <= y1 + 48 ? 10000 : 0;
  const OwSaveData *d = OwSavedPlayers();
  for (int p = -1; d && p < kOwPlayers; p++) {
    if (p >= 0 && !d->player[p].zone)
      continue;
    int x = p < 0 ? d->window_x0 + d->xpos / 16 : d->player[p].x0 + d->player[p].x / 16;
    int y = p < 0 ? d->window_y0 + d->ypos / 16 : d->player[p].y0 + d->player[p].y / 16;
    if (x >= x0 && x <= x1 && y >= y0 && y <= y1)
      n += 10000;
  }
  return n;
}

// A stronghold that is new to a saved world goes where nobody has dug or built; from then on its place is saved. If there
// is no such place, its walls and rooms replace what was there, and edits outside them stay. A saved world also closes
// its rooms again. The same edits on every machine: this follows the saved world alone.
void OwFortBoot(void) {
  for (int f = 0; f < OwFortCount(); f++) {
    if (!g_ow.forts.place[f])
      g_ow.forts.place[f] = OwFortChoose(g_ow.seed, f, EditsIn, false);
    if (OwFortSetPlaces(g_ow.forts.place))
      OwWorldForget();
    if (Log())
      printf("ow fort %d stands at %d,%d (candidate %d)\n", f + 1, OwFortSiteAt(g_ow.seed, f)->x, OwFortSiteAt(g_ow.seed, f)->y, g_ow.forts.place[f]);
  }
  for (int f = 0; f < OwFortCount(); f++) {
    const OwFortSite *s = OwFortSiteAt(g_ow.seed, f);
    const OwFortDef *d = OwFortDefAt(f);
    int changed = 0;
    if (OwStoryBossBeaten(d->number))  // Saved while he was still falling.
      OwFortBossBeaten(&g_ow.forts, f);
    for (int y = 0; y < d->h; y++)
      for (int x = -kFortApron; x < d->w; x++) {
        if (x < 0 && OwFortRoomAt(f, x, y) < 0)
          continue;
        uint8_t gen = OwGenTile(g_ow.seed, s->x + x, s->y + y), now = OwWorldTile(&g_ow.edits, g_ow.seed, s->x + x, s->y + y);
        uint8_t want = OwFortTile(&g_ow.forts, f, x, y);
        if (want == kMatAir && gen != kMatCastleStone && gen != kMatWater)
          want = gen;
        if ((gen == kMatCoin && now == kMatAir) || (gen == kMatCoinBlock && now == kOwUsedBlock))
          continue;  // Taken.
        if (now != want && !(now == kOwTorch && want != kMatCastleStone))
          OwStoreSet(&g_ow.edits, s->x + x, s->y + y, want == gen ? kOwNoEdit : want), changed++;
      }
    if (changed)
      printf("Open world: stronghold %d at %d,%d: %d tiles set\n", d->number, s->x, s->y, changed);
  }
}
