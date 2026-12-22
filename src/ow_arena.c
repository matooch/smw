// Arena zones (ticket 084b); see ow_arena.h.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_arena.h"
#include "ow_boss.h"
#include "ow_mode.h"
#include "ow_enemy.h"
#include "ow_items.h"
#include "ow_pad.h"
#include "ow_rebase.h"
#include "ow_world.h"
#include "ow_zones.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

enum {
  // The zone's window, far from everything: the fights, villages and strongholds of the world are out of its reach.
  kFarColumn = 0x07000000, kFarStep = 1024,
  kKoopaling = 0x29,  // Lemmy or Wendy, and their dummies (spr_table1570 set). spr_table151c:
  kInPipe = 0, kRising = 1, kOut = 2,
  kDuckFrames = 24, kFallHp = 4,
};

static OwBoss *Fight(void) { return &g_ow.bosses[g_ow.arena - 1]; }

static bool Is(int k, int state) {
  return spr_current_status[k] == 8 && spr_spriteid[k] == kKoopaling && spr_table151c[k] == state;
}

static void ClearEndings(void) {
  timer_end_level = timer_end_level_via_keyhole = timer_bonus_game_end = 0;
  misc_currently_active_boss_end_cutscene = misc_exit_level_action = counter_sublevels_entered = 0;
  flag_active_bonus_game = in_yoshi_wings_bonus_area = flag_use_secondary_entrance = 0;
  player_current_state = flag_sprites_locked = 0;
}

static void LoadRoom(int level, int music) {
  ClearEndings();
  flag_pause = 0;
  yoshi_carry_over_levels_flag = 0;
  mirror_current_layer1_xpos = mirror_current_layer2_xpos = 0;
  for (int p = 0; p < 4; p++) {  // Everything in the air stays behind.
    g_ow.throws[p] = (OwThrows){0};
    g_ow.bombs[p] = (OwBombRack){0};
    g_ow.swing[p] = (OwSwing){0};
    g_ow.mine_left[p] = 0;
  }
  g_ow.spr_paid = 0;
  memset(g_ow.spr_hp, 0, sizeof(g_ow.spr_hp));
  memset(g_ow.raider, 0, sizeof(g_ow.raider));
  g_ow.town = (OwTown){0};
  g_ow.respawn_who = 0;
  player_xspeed = player_yspeed = 0;
  player_carrying_something_flag1 = player_carrying_something_flag2 = 0;
  OwLoadStockLevel(level);
  io_music_ch1 = music < 0 ? misc_music_register_backup & 0x3f : music;
}

void OwArenaEnter(int fight, int zone) {
  const OwBoss *b = &g_ow.bosses[fight];
  g_ow.arena = fight + 1;
  g_ow.arena_x = b->arena.lantern;
  g_ow.arena_floor = b->arena.floor;
  g_ow.window_x0 = kFarColumn + zone * kFarStep;
  g_ow.window_y0 = 0;
  LoadRoom(kOwBossDefs[b->kind].level, -1);
  g_ow.arena_px = player_xpos, g_ow.arena_py = player_ypos;
}

void OwArenaHome(int32_t *x0, uint16_t *y0, int *x, int *y) {
  int top = g_ow.arena_floor - 16;
  *x0 = (g_ow.arena_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
  *y0 = top < 0 ? 0 : top > kOwWorldRows - kOwWindowH ? kOwWorldRows - kOwWindowH : top;
  *x = (g_ow.arena_x - *x0) * 16, *y = (g_ow.arena_floor - *y0) * 16 - 32;
}

static bool g_leaving;  // Only during OwArenaLeave.
static int g_home_x, g_home_y;

void OwArenaLeave(void) {
  OwArenaHome(&g_ow.window_x0, &g_ow.window_y0, &g_home_x, &g_home_y);
  g_ow.arena = 0;
  g_leaving = true;
  LoadRoom(kOwBootLevel, 0x80);  // The world has no music: fade out.
  g_leaving = false;
  timer_player_hurt = 127;
}

bool OwArenaSpawn(uint16_t *x, uint16_t *y) {
  if (!g_leaving) return false;
  *x = g_home_x, *y = g_home_y;
  mirror_current_layer1_xpos = g_home_x > 128 ? g_home_x - 128 : 0;
  mirror_current_layer1_ypos = g_home_y > 112 ? g_home_y - 112 : 0;
  return true;
}

// Runs before the game's mode, so whatever the frame before has started is taken back before it does anything.
void OwArenaStep(void) {
  OwBoss *b = Fight();
  if (misc_game_mode >= 17 && misc_game_mode < 20) return;  // Loading and fading in.
  bool over = timer_end_level || misc_currently_active_boss_end_cutscene;
  if (over || misc_game_mode != 20 || counter_sublevels_entered || timer_end_level_via_keyhole || flag_active_bonus_game ||
      misc_exit_level_action || player_current_state >= 9) {
    if (getenv("SMW_OW_LOG"))
      printf("ow arena f%u caught an ending: timer %d cutscene %d mode %d player %d\n", g_ow.clock, timer_end_level,
             misc_currently_active_boss_end_cutscene, misc_game_mode, player_current_state), fflush(stdout);
    ClearEndings();
    misc_game_mode = 20;
    if (over)
      OwBossRoomOver(b, OwZonePlayer(0));
    else  // Not the boss's end: these players leave.
      for (int s = 0; s < OwZoneSlots(); s++) b->players &= ~(1 << OwZonePlayer(s));
    return;
  }
  for (int k = 0; k < 12; k++) {
    if (spr_table1570[k]) continue;
    if (b->state == kBossIntro && Is(k, kInPipe)) spr_decrementing_table1540[k] = 48;  // Nobody comes out before the fight is on.
    if (Is(k, kRising)) memset(b->open_hits, 0, sizeof(b->open_hits));
  }
}

bool OwArenaFell(int slot) {
  OwHp *hp = &g_ow.hp[slot];
  if (!OwBossShield(slot) && (OwBossAlive(Fight()) >> OwZonePlayer(slot) & 1)) {
    if (hp->hp <= kFallHp) return false;  // Also a death by damage: HP is 0 then.
    hp->hp -= kFallHp;
  } else if (!hp->hp) {
    OwHpFill(hp);  // Hurt after the fight ended, on the way out.
  }
  player_xpos = player_current_xpos = g_ow.arena_px;
  player_ypos = player_current_ypos = g_ow.arena_py;
  player_xspeed = player_yspeed = player_current_state = 0;
  timer_player_hurt = 120;
  io_sound_ch1 = 4;
  return true;
}

int OwArenaTouch(void) { return kOwBossDefs[Fight()->kind].touch; }

// Takes the HP. True when that crosses a third: the stock boss, who counts to three, then takes one of his hits.
static bool Struck(int k, int slot, int damage, bool bomb) {
  OwBoss *b = Fight();
  int player = OwZonePlayer(slot);
  if (b->open_hits[player] || !OwBossRoomHit(b, player, damage, bomb)) return false;  // One hit each while he is out.
  if (OwBossThirds(b) > spr_table1534[k]) {
    spr_table1534[k] = OwBossThirds(b) - 1;  // His hurt state adds the last one.
    return true;
  }
  if (spr_decrementing_table1540[k] > kDuckFrames) spr_decrementing_table1540[k] = kDuckFrames;
  return false;
}

bool OwArenaStomp(uint8_t k) {
  return spr_table1570[k] || Struck(k, SmwPlayerCtxLoaded(), 2 * OwStompDamage(), false);  // BALANCE: doubled for bosses.
}

bool OwArenaToolHit(int slot, uint8_t item, int damage, int x, int y, int w, int h) {
  bool touched = false;
  for (int k = 0; k < 12; k++) {
    CollInfo ci;
    if (!Is(k, kOut)) continue;
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
    int sx = (int16)(ci.r4 | ci.r10 << 8), sy = (int16)(ci.r5 | ci.r11 << 8);
    if (sx >= x + w || sx + ci.r6 <= x || sy >= y + h || sy + ci.r7 <= y) continue;
    touched = true;
    if (spr_table1570[k] || Struck(k, slot, damage, item == kOwItemBomb))
      Spr029_KoopaKid_WendyLemmy_Struck(k);
  }
  return touched;
}

bool OwArenaBlink(uint8_t k) { return !spr_table1570[k] && Fight()->flash & 2; }

// SMW_OW_SCRIPT with SMW_OW_ARENA=lemmy. 70: go in and win. 71: lose the first fight on purpose, then win. 72: walk
// outside meanwhile. 73: go in, fight for 10 seconds, leave with "go home".
bool OwArenaScript(int script, unsigned tick, uint32_t *pad) {
  enum { kRight = 0x80, kLeft = 0x40, kRun = 2, kJump = 1 };
  static int fights, was = -1;
  static unsigned in_room;
  static bool held;
  *pad = 0;
  const OwArena *room = OwBossTestArena();
  if (!g_ow.booted || misc_game_mode != 20 || !room->height || g_ow.clock < 200) return true;
  int player = OwZoneLocalPlayer(), slot = 0;
  for (int s = 0; s < OwZoneSlots(); s++)
    if (OwZonePlayer(s) == player) slot = s;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8, y = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32;
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag), blade = OwItem(OwInvSelectedItem(&g_ow.inv[slot]))->tool.kind == kToolMelee;
  bool power = g_ow.inv[slot].equip >= kOwItemCape;  // A cape or a flower (SMW_OW_EQUIP=17, 18).
  int to = x;
  bool jump = false;
  if (g_ow.arena != was && (was = g_ow.arena)) fights++;
  if (!g_ow.arena) {
    in_room = 0;
    if (script != 72 && (g_ow.story.beaten || (script == 73 && fights))) return true;  // Stay.
    int gate = (room->gate_in - g_ow.window_x0) * 16;
    to = gate - 24;
    if (script == 72 && !g_ow.story.beaten) to -= tick % 200 < 100 ? 170 : 210, jump = tick % 50 < 25;  // Then wait there for the others.
    if (script != 72 && !g_ow.bosses[0].kind && abs(x - to) < 10 && tick % 30 == 0) *pad = kPadPlace;
  } else {
    if (script == 73 && ++in_room > 600) {
      *pad = kPadInv;
      return true;
    }
    if (script == 71 && fights == 1) return true;
    int k = 0;
    while (k < 12 && !(spr_current_status[k] == 8 && spr_spriteid[k] == kKoopaling && !spr_table1570[k])) k++;
    if (k == 12) return true;
    int state = spr_table151c[k], bx = GetSprXPos(k) + 8, by = GetSprYPos(k) + 8;
    static int side = 1;
    if (!air && (state == kRising || state == kOut)) side = bx < 72 ? 1 : bx > 184 ? -1 : x < bx ? -1 : 1;
    if (state == kInPipe) {
      to = 128;
    } else if (state > kOut || Fight()->open_hits[player]) {
      to = bx < 128 ? bx + 64 : bx - 64;
    } else if (blade || power) {  // Beside him, swinging, spinning or throwing fire.
      to = bx + side * 30;
      if (state == kOut && abs(x - to) < 12) {
        *pad = tick % 8 == 2 ? power ? kPadPower : kPadBreak : side > 0 ? kLeft : kRight;
        to = x;
        jump = y > by + 14 || (air && y > by);
      }
    } else {  // Up beside him, then down on his head.
      bool above = y < by - 14;
      to = above ? bx : bx + side * 34;
      jump = air ? !above || (int8)*SmwPlayerCtxByte(slot, &player_yspeed) < 0 : state == kOut && abs(x - to) < 8;
    }
    for (int i = 0; i < 12; i++) {  // The loose fireballs and the dummies are jumped.
      if (i == k || spr_current_status[i] != 8 || (spr_spriteid[i] == kKoopaling && spr_table151c[i] != kOut)) continue;
      int d = GetSprXPos(i) + 8 - x;
      if (!air && abs(d) < 40 && abs(GetSprYPos(i) + 16 - y) < 32) jump = true, to = d < 0 ? x + 40 : x - 40;
    }
  }
  if (jump && !air && held) jump = false;  // SMW wants a fresh press.
  held = jump;
  if (jump) *pad |= kJump;
  if (to < x - 4) *pad |= kLeft;
  if (to > x + 4) *pad |= kRight;
  return true;
}
