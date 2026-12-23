// Boss framework, the game side (ticket 084): players, Goombas, gates, sounds and drawing around ow_boss.c.
//
// A fight is shared state. The players of one room can be in two zones (they split at 224 px and Bramblebrow's room is
// 448 px wide), so the primary zone steps the fight once a frame, and each player's own context records where the player
// stands and takes and gives hits. Each zone spawns and counts its own Goombas.
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include "ow_boss.h"
#include "ow_arena.h"
#include "ow_edit.h"
#include "ow_enemy.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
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

bool OwBossStart(int kind, int stronghold, const OwArena *arena) {
  OwBoss *slot = NULL;
  for (int i = kOwBossSlots - 1; i >= 0; i--) {
    OwBoss *b = &g_ow.bosses[i];
    if (!b->kind) slot = b;
    else if (b->arena.x0 == arena->x0 && b->arena.floor == arena->floor) return false;  // Already on.
  }
  if (!slot || kind <= kOwBossNone || kind >= kOwBossKinds || !kOwBossDefs[kind].hp || (kOwBossDefs[kind].level && !g_ow_zones))
    return false;
  OwBossBegin(slot, kind, stronghold, arena);
  if (Log())
    printf("ow boss f%u countdown at %d,%d\n", g_ow.clock, arena->x0, arena->floor), fflush(stdout);
  return true;
}

static void Gate(const OwArena *a, int x, bool shut) {
  for (int i = 1; i <= 2; i++)
    OwWriteCastleTile(x, a->floor - i, shut ? kMatCastleStone : kMatAir);
}

static void StepFight(OwBoss *b) {
  int state = b->state, hp = b->hp;
  b->minions = b->minion_count;
  b->minion_count = 0;
  OwBossStep(b);
  if (state >= kBossWipe && !b->kind) Gate(&b->arena, b->arena.gate_in, false);
  // Not on frame 0: the first player's pad is read a frame late, and the stone would crush them in the gateway.
  if (b->kind && b->state == kBossIntro && b->timer == 4) Gate(&b->arena, b->arena.gate_in, true);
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
  if (b->state == kBossCall && b->timer == 1)
    for (int i = 0; i < b->spots; i++) {
      int near = -1;
      for (int p = 0; p < 4; p++)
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

void OwBossGameStep(void) {
  // Offline, Start stops the fight too.
  if (flag_pause && !g_simultaneous_coop) return;
  for (int i = 0; i < kOwBossSlots; i++) {
    OwBoss *b = &g_ow.bosses[i];
    if (!b->kind) continue;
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
  return b && (b->state == kBossIntro || b->state == kBossBeaten);
}

static int Hit(OwBoss *b, int player, int body, int damage, bool bomb) {
  int before = b->hp, state = b->state;
  if (!OwBossHit(b, player, body, damage, bomb)) return 0;
  io_sound_ch3 = 40;
  if (!b->hp && b->kind != kOwBossBowser)  // On this very frame: nothing that happens later can take the key away.
    OwStoryGiveKey(player, b->stronghold);
  if (!b->hp && b->stronghold == 7)
    for (int s = 0; s < OwZoneSlots(); s++)
      if (OwZonePlayer(s) == player) OwInvAdd(&g_ow.inv[s], 124);
  if (Log())
    printf("ow boss f%u hit by p%d in %s: hp %d -> %d%s\n", g_ow.clock, player, kOwBossDefs[b->kind].states[state].name,
           before, b->hp, b->hp || b->kind == kOwBossBowser ? "" : ", key given"), fflush(stdout);
  return before - b->hp;
}

int OwBossRoomHit(OwBoss *b, int player, int damage, bool bomb) { return Hit(b, player, 0, damage, bomb); }

void OwBossRoomWon(OwBoss *b, int player) {
  if (b->state == kBossBeaten) return;
  b->hp = 0;
  OwStoryGiveKey(player, b->stronghold);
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
    if (!in || !OwBossFighting(b) || (OwBossFlags(b, 0) & kBossSafe) || player_current_state) continue;
    int head = y - (player_current_power_up && !player_ducking_flag ? 26 : 14);
    const OwBossDef *def = &kOwBossDefs[b->kind];
    for (int j = 0; j < kOwBossShots; j++) {
      OwBossShot *s = &b->shot[j];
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
        Hit(b, player, j, 2 * OwStompDamage(), false);  // BALANCE: doubled for bosses.
        b->calm[player] = 12;
        io_sound_ch1 = 2;
        BoostMarioSpeed();
        if (!open) player_xspeed = x < (x0 + x1) / 2 ? -32 : 32;  // His thorns throw the player off.
      } else if (!player_in_air_flag || (int8)player_yspeed >= 0 || y > y0 + 16) {  // Rising past his head is no touch.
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
  default: return 0;
  }
}

bool OwBossToolHit(int slot, uint8_t item, int x, int y, int w, int h) {
  int player = OwZonePlayer(slot);
  OwBoss *b = FightOf(player);
  if (!b || (OwBossFlags(b, 0) & kBossSafe)) return false;
  if (g_ow.arena) return OwArenaToolHit(slot, item, ToolDamage(item), x, y, w, h);
  x -= OriginX(b), y -= OriginY(b);
  bool touched = false;
  for (int j = 0; j < 2 && !(touched && !b->hp); j++) {
    int x0, y0, x1, y1;
    if (!b->body[j].alive) continue;
    OwBossBox(b, j, &x0, &y0, &x1, &y1);
    if (x >= x1 || x + w <= x0 || y >= y1 || y + h <= y0) continue;
    touched = true;
    Hit(b, player, j, ToolDamage(item), item == kOwItemBomb);
  }
  return touched;
}

// Returns a dead fighter to the lantern, where it waits for the end of the fight.
bool OwBossRespawn(int slot) {
  int player = OwZonePlayer(slot);
  OwBoss *b = FightOf(player);
  if (!b) return false;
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
    int n = !b->kind || b->state == kBossCountdown ? 0 : b->state == kBossBeaten ? 4 : 2;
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
  if (!b) return false;
  *x = b->arena.lantern * 16, *y = b->arena.floor * 16 - 32;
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

typedef struct Line { Ppu *ppu; uint32_t *out; int y; } Line;  // y: window px.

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

static void Dot(const Line *l, int x, uint32_t rgb) {
  Ppu *ppu = l->ppu;
  if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
      ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)  // Players, enemies and front tiles stay in front.
    return;
  l->out[x] = ppu->brightnessMult[rgb >> 19 & 31] << 16 | ppu->brightnessMult[rgb >> 11 & 31] << 8 | ppu->brightnessMult[rgb >> 3 & 31];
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

static uint32_t GoombaRgb(Ppu *ppu, int frame, int x, int y, bool closed) {
  if (closed && y >= 6 && y <= 8 && x >= 2 && x <= 8 && x != 5) {  // Shut lids: the cap's color and a line.
    if (y == 7) return 1u << 24 | ArtColor('#');
    x = 11, y = 8;
  }
  int tile = 0xa8 + 2 * frame + (x >> 3) + (y >> 3) * 16;
  const uint16_t *t = &ppu->vram[(PPU_objTileAdr1(ppu) + tile * 16 + (y & 7)) & 0x7fff];
  const uint16_t *hi = &ppu->vram[(PPU_objTileAdr1(ppu) + tile * 16 + 8 + (y & 7)) & 0x7fff];
  int s = 7 - (x & 7);
  int c = (*t >> s & 1) | (*t >> (s + 8) & 1) << 1 | (*hi >> s & 1) << 2 | (*hi >> (s + 8) & 1) << 3;
  if (!c) return 0;
  uint32_t v = ppu->cgram[0xa0 + c];
  return 1u << 24 | (v & 31) << 19 | (v >> 5 & 31) << 11 | (v >> 10 & 31) << 3;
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

bool OwBossDrawn(void) {
  if (g_ow.arena && (OwArenaRoof() || OwArenaLava() || OwArenaBridge())) return true;
  for (int i = 0; i < kOwBossSlots; i++)
    if (g_ow.bosses[i].kind && g_ow.bosses[i].state != kBossCountdown && !kOwBossDefs[g_ow.bosses[i].kind].level) return true;
  return false;
}

void OwBossDrawLine(Ppu *ppu, uint32_t *line, int y) {
  int cam = (int16)mirror_current_layer1_xpos;
  Line l = {ppu, line, y + (int16)(mirror_current_layer1_ypos + shaking_layer1_disp_y)};
  if (g_ow.arena && OwArenaLava()) WendyLine(&l);
  if (g_ow.arena && OwArenaBridge()) BridgeLine(&l);
  if (OwArenaRoof()) RoofLine(&l);
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    int64_t left = ((int64_t)b->arena.x0 - g_ow.window_x0) * 16 - cam;
    if (!b->kind || kOwBossDefs[b->kind].level || b->state == kBossCountdown || left > 1024 || left + OwBossWidth(b) < -512) continue;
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
