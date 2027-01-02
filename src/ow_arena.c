// Arena zones (ticket 084b); see ow_arena.h.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_arena.h"
#include "ow_boss.h"
#include "ow_mode.h"
#include "ow_enemy.h"
#include "ow_level.h"
#include "ow_items.h"
#include "ow_farm.h"
#include "ow_npc.h"
#include "ow_village.h"
#include "ow_pad.h"
#include "ow_rebase.h"
#include "ow_rng.h"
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
  kInPipe = 0, kRising = 1, kOut = 2, kDucking = 3, kHurt = 4,
  kDuckFrames = 24, kFallHp = 4,
  // Iggy: the ends of the platform, and his way back up. Hanging, then up, then a run inwards at 1 px a frame.
  kEdgeLeft = 0x20, kEdgeRight = 0xd8, kEdgeHalf = (kEdgeRight - kEdgeLeft) / 2,
  kClimbRun = 48, kClimbUp = 16, kClimbHang = 40, kIggyBall = 0xa7, kLavaBubble = 0x33,
  // Larry: he hangs below the rim, climbs the chain, stays up there while it snaps, drops and runs in. His stomp starts with a
  // jump on the spot. spot[]:
  kChainHang = 30, kChainUp = 48, kSnapHang = 24, kChainDrop = 16, kChainLow = 32, kChainTop = 40,
  kFarTilt = 0x28, kNearTilt = 0x18, kTiltWait = 64, kLeanWait = 240, kSlamSpeed = 3, kHopFrames = 30, kStompWait = 150,
  kTiltTo = 0, kTiltHold = 1, kSlam = 2, kHop = 3, kHopSide = 4, kIdle = 5, kBroken = 6,  // Next angle, rest before it, fast; frames left of his jump and its way; frames to the next; the side without a chain.
  // The hall: he shakes, drops, and stays down. A shorter time down is an opening that ends early.
  kDropWarning = 30, kDropOpen = 70, kDropStun = 40, kDropUp = 2,
  kMorton = 0, kRoy = 1, kLudwig = 2,  // spr_table00c2.
  // Roy: he shakes, silent for a feint; the spring back up between two drops; the leap from wall to wall.
  kRoyWarning = 24, kFeintWait = 60, kSpringUp = 96, kKick = 2, kKickWarning = 30, kKickY = 96, kKickSpeed = 36,
  // Ludwig: spr_table1528, which counts his movements.
  kFire = 0, kSpin = 1, kLeap = 2, kSpinWarning = 30, kHallLeft = 24, kHallRight = 360,
  kLudwigFire = 0x34, kSlowFire = 16,
  // Wendy: five pipes with a ledge between each two. She and her dummies shake three of them, or four, and come up.
  kPipes = 5, kPipeX = 32, kPipeStep = 48, kPipeTop = 320, kLedgeTop = 336,
  kPipeShake = 20, kPipeRise = 80, kWendyOut = 48, kDummyStill = 12, kLooseFire = 0xb6, kFireWait = 48,
  // The tide, in the order of its frames: it falls, lies still, rises to just below the ledges, and covers them.
  kTideFall = 40, kTideWarning = 90, kTideHigh = 120, kLavaLow = 400, kLavaNear = 352, kLavaHigh = 326,
  kRingHold = 40, kRingLife = 255, kRingLeaves = 12,
  // Bowser: the car, and spr_table151c from which on he fights. spr_table1534 of a Mechakoopa: the player who threw it + 1.
  kCar = 0xa0, kBall = 0xa1, kMechakoopa = 0xa2, kThrowBlock = 0x53, kCarFights = 7, kCarBounces = 9, kCarBox = 36, kCarryReach = 24,
};

static OwBoss *Fight(void) { return &g_ow.bosses[g_ow.arena - 1]; }

static bool Is(int k, int state) {
  return spr_current_status[k] == 8 && spr_spriteid[k] == kKoopaling && spr_table151c[k] == state;
}

static bool Hall(void) { return (misc_nmito_use_flag & 0xc1) == 0xc0; }

static bool Bowser(void) { return g_ow.arena && Fight()->kind == kOwBossBowser; }

static bool Wendy(void) { return g_ow.arena && Fight()->kind == kOwBossWendy; }

static bool Larry(void) { return g_ow.arena && Fight()->kind == kOwBossLarry; }

static int Koopaling(void) {  // His slot, or -1. For Lemmy's room see Is().
  for (int k = 0; k < 12; k++)
    if (spr_current_status[k] == 8 && spr_spriteid[k] == kKoopaling) return k;
  return -1;
}

// Where he stands on the tilted floor: the middle of his feet, 16 px up. The game's point has rubbish above its low bytes.
static void IggyAt(int k, int *x, int *y) {
  PointU16 pt = Spr029_KoopaKid_IggyLarry_01FD50(k);
  *x = (uint8)pt.x, *y = (int8)pt.y - OwArenaHop();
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
  for (int p = 0; p < kOwPlayers; p++) {  // Everything in the air stays behind.
    g_ow.throws[p] = (OwThrows){0};
    g_ow.bombs[p] = (OwBombRack){0};
    g_ow.swing[p] = (OwSwing){0};
    g_ow.mine_left[p] = 0;
  }
  g_ow.spr_paid = g_ow.spr_wild = 0;
  memset(g_ow.spr_hp, 0, sizeof(g_ow.spr_hp));
  memset(g_ow.raider, 0, sizeof(g_ow.raider));
  memset(g_ow.ghost, 0, sizeof(g_ow.ghost));
  g_ow.town = (OwTown){0};
  g_ow.respawn_who = 0;
  player_xspeed = player_yspeed = 0;
  player_carrying_something_flag1 = player_carrying_something_flag2 = 0;
  for (int s = 0; s < kOwPlayers; s++) g_ow.acts[s].carry = 0;
  OwLoadStockLevel(level);
  io_music_ch1 = music < 0 ? misc_music_register_backup & 0x3f : music;
}

// Their face and name both come from this number (ow_npc.c, ow_villager.h).
unsigned OwArenaFriend(unsigned players, int *role, int *level) {
  const OwFolk *f = OwFolkBest(&g_ow.folks, players, level);
  int32_t left = f ? f->left : OwNearestVillageStart(g_ow.seed, g_ow.spawn_x);
  int home = f ? f->home : kNpcGuide;
  if (!f) f = OwFolkFind(&g_ow.folks, left, home);
  OwPersona who;
  *role = OwTownOf(&g_ow.towns, left) < 0 ? home % kNpcRoles : kNpcGuide;
  return OwWhoLives(&g_ow.towns, g_ow.seed, left, home, 5, f ? f->gen : 0, &who) % 480;
}

void OwArenaEnter(int fight, int zone) {
  const OwBoss *b = &g_ow.bosses[fight];
  g_ow.arena = fight + 1;
  g_ow.arena_x = b->arena.lantern;
  g_ow.arena_floor = b->arena.floor;
  g_ow.window_x0 = kFarColumn + zone * kFarStep;
  g_ow.window_y0 = 0;
  misc_m7_rotation = counter_direction_to_tilt_platform = counter_tilting_platform_phase = 0;
  bowserbattle_var14b0 = bowserbattle_var14b1 = bowserbattle_var14b5 = bowserbattle_var14b6 = bowserbattle_var14b8 = 0;  // Left over from a lost fight.
  LoadRoom(kOwBossDefs[b->kind].level, -1);
  if (Wendy()) {  // The stock room has seven pipes side by side.
    static const uint16_t kColumns[3][3] = {{0x133, 0x134, kMap16Blank}, {0x09d, 0x09e, 0x130}, {0x133, 0x134, kMap16Blank}};
    for (int i = 0; i < 3 * 14; i++) {
      int at = (kPipeTop / 16 + i / 14) * 16 + 1 + i % 14, block = kColumns[i / 14][i % 14 % 3];
      blocks_map16_table_lo[at] = block, blocks_map16_table_hi[at] = block >> 8;
    }
  }
  g_ow.arena_px = player_xpos, g_ow.arena_py = player_ypos;
  if (Bowser()) {
    OwBoss *f = Fight();
    int role, level;
    f->spot[kFriendWho] = OwArenaFriend(f->players, &role, &level);
    f->spot[kFriendRole] = role, f->spot[kFriendLevel] = level;
    g_ow.arena_px = 120, g_ow.arena_py = 160;  // The room itself puts them there later.
  }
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

// ---- Carrying. OwActs says who holds what: a slot's OwActs stay with its player when others leave, the game's own note doesn't.

bool OwArenaCarries(void) { return Bowser(); }

static void Carried(void) {
  for (int k = 0; k < 12; k++) {
    int s = 0;
    while (s < OwZoneSlots() && (g_ow.acts[s].carry & kOwCarrySlot) != k + 1) s++;
    if (spr_current_status[k] != 11) {
      if (s < OwZoneSlots()) g_ow.acts[s].carry = 0;
    } else if (s < OwZoneSlots()) {
      SmwCoopGiveSprite(k, s);
    } else {
      spr_current_status[k] = 9;  // Its carrier has left.
    }
  }
}

void OwCarryLost(int slot) {
  int k = (g_ow.acts[slot].carry & kOwCarrySlot) - 1;
  g_ow.acts[slot].carry = 0;
  if (k < 0 || spr_current_status[k] != 11) return;
  spr_current_status[k] = 9;
  if (getenv("SMW_OW_LOG")) printf("ow carry f%u %d without its carrier\n", g_ow.clock, k), fflush(stdout);
}

void OwCarryInput(int slot) {
  OwActs *a = &g_ow.acts[slot];
  if (!OwArenaCarries()) return;
  if (a->carry) {
    bool up = io_controller_hold1 & 8 || (a->aimed == kOwAimPointer && (a->wy - g_ow.window_y0) * 16 < (int16)player_ypos);
    if (a->press & kOwActBreak) {
      if (a->aimed == kOwAimPointer && !up) player_facing_direction = (a->wx - g_ow.window_x0) * 16 > (int16)player_xpos;  // Toward the pointer.
      a->carry |= up ? kOwCarryUp : kOwCarryThrow;
    }
  } else {
    int best = -1, near = kCarryReach + 1;
    if (!(a->press & kOwActPlace) || player_riding_yoshi_flag) return;
    for (int k = 0; k < 12; k++) {
      int dx = abs((int16)(GetSprXPos(k) - player_xpos)), dy = abs((int16)(GetSprYPos(k) - 16 - player_ypos));
      if (spr_current_status[k] == 9 && (spr_spriteid[k] == kMechakoopa || spr_spriteid[k] == kThrowBlock) && dy <= kCarryReach && dx < near)
        near = dx, best = k;
    }
    if (best < 0) return;
    a->carry = best + 1;
    spr_current_status[best] = 11;
    SmwCoopGiveSprite(best, slot);
    player_carrying_something_flag1 = 1;
    timer_display_player_pick_up_pose = 8;
  }
  a->used |= a->held & (kOwActBreak | kOwActPlace);  // The hotbar rests.
  a->held &= ~a->used, a->press &= ~a->used;
}

bool OwCarryHolds(uint8_t k) {
  int slot = SmwPlayerCtxLoaded(), how = g_ow.acts[slot].carry & ~kOwCarrySlot;
  if (!how) return true;
  io_controller_hold1 = (io_controller_hold1 & ~15) | (how & kOwCarryDrop ? 0 : how & kOwCarryUp ? 8 : player_facing_direction ? 1 : 2);
  spr_table1534[k] = how & kOwCarryDrop ? 0 : OwZonePlayer(slot) + 1;
  if (getenv("SMW_OW_LOG"))
    printf("ow carry f%u p%d lets go of %d, how %d, at %d,%d\n", g_ow.clock, OwZonePlayer(slot), k, how, GetSprXPos(k), GetSprYPos(k)), fflush(stdout);
  return false;
}

static void RoofStep(OwBoss *b);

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
  if (OwArenaTilts()) {
    int k = Koopaling(), x = k < 0 ? 0 : spr_xpos_lo[k];
    b->hp_max = kEdgeHalf;
    b->hp = b->state == kBossBeaten || k < 0 ? 0 : IntMin(kEdgeHalf, IntMax(1, IntMin(x - kEdgeLeft, kEdgeRight - x)));
    if (b->state == kBossIntro) timer_wait_before_next_tilting_platform_phase = 64;  // Level until the fight is on.
    for (int i = 0; i < 12 && Larry(); i++)  // His stock room has fire leaping from the lava: too much with two balls.
      if (spr_spriteid[i] == kLavaBubble) spr_current_status[i] = 0;
    return;
  }
  if (Hall()) {
    if (flag_sprites_locked)  // The pillars come down: nobody moves, but nobody has left.
      for (int s = 0; s < OwZoneSlots(); s++) b->away[OwZonePlayer(s)] = 0;
    return;
  }
  if (OwArenaCarries()) Carried();
  if (Bowser()) {
    RoofStep(b);
    return;
  }
  if (Wendy())
    for (int i = 5; i <= 7; i += 2) {  // The last third's two loose fireballs: each waits at its wall, then flies.
      if (b->state != kBossBeaten && OwBossThirds(b) < 2) spr_current_status[i] = 0, spr_spriteid[i] = 0;
      else if (b->state == kBossWalk && spr_spriteid[i] != kLooseFire) {
        spr_current_status[i] = 8;
        spr_spriteid[i] = kLooseFire;
        InitializeNormalSpriteRAMTables(i);
        spr_decrementing_table1540[i] = kFireWait;
        spr_xspeed[i] = i == 5 ? 16 : -16, spr_yspeed[i] = 16;
      }
      if (spr_decrementing_table1540[i]) SetSprXYPos(i, i == 5 ? 20 : 220, 230);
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
    int cost = OwWears(&g_ow.inv[slot], kOwItemEmberCloak) ? 0 : kFallHp;
    if (hp->hp > cost) hp->hp -= cost;
    else if (!hp->hp || !OwLastLight(slot)) return false;  // 0: a death by damage.
  } else if (!hp->hp) {
    OwHpFill(hp);  // Hurt after the fight ended, on the way out.
  }
  if (OwArenaTilts()) g_ow.arena_px = HIBYTE(misc_m7_rotation) ? 168 : 72, g_ow.arena_py = -48;  // From above, to the high side.
  player_xpos = player_current_xpos = g_ow.arena_px;
  player_ypos = player_current_ypos = g_ow.arena_py;
  player_xspeed = player_yspeed = player_current_state = 0;
  player_in_air_flag = 36;  // Else a tilting floor puts him back where he stood on it, and he falls again at once.
  timer_player_hurt = 120;
  io_sound_ch1 = 4;
  return true;
}

// In the hall spr_table1528 is set from the warning until he walks again, and spr_decrementing_table1540 while he is down.
// Ludwig's opening is his fire. HallFalls: an attack with his whole weight.
static bool Ludwig(int k) { return spr_table00c2[k] == kLudwig; }
static bool InShell(int k) { return Ludwig(k) && spr_table1528[k] == kSpin; }
static bool HallDown(int k) { return Ludwig(k) ? spr_table1528[k] == kFire : spr_table1528[k] && spr_decrementing_table1540[k]; }
static bool HallFalls(int k) {
  return spr_table1528[k] && !Fight()->step && (InShell(k) || !spr_decrementing_table1540[k]);
}

static bool g_ring_hits;  // Only while it does.

int OwArenaTouch(void) {
  const OwBossDef *def = &kOwBossDefs[Fight()->kind];
  int k = spr_current_slotid;
  if (Bowser()) return spr_spriteid[k] == kMechakoopa || (spr_spriteid[k] == kCar && spr_table151c[k] != kCarBounces) ? def->touch : def->heavy;
  return g_ring_hits || (Wendy() && spr_spriteid[k] == kLooseFire) || spr_spriteid[k] == kIggyBall || (Hall() && spr_spriteid[k] == kKoopaling && HallFalls(k)) ? def->heavy : def->touch;
}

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

// ---- Wendy. Her pipes are her own; the stock code hurts her, takes her down and sinks her.

static int PipeAt(int i) { return kPipeX + i * kPipeStep; }

static int LavaTop(const OwBoss *b) {
  int t = b->spot[0], near = b->spot[1] - kTideHigh, warned = t - near + kTideWarning;
  if (t < kTideFall) return kLavaHigh + (kLavaLow - kLavaHigh) * t / kTideFall;
  if (t >= near) return IntMax(kLavaHigh, kLavaNear - 2 * (t - near));
  return warned > 0 ? kLavaLow - (kLavaLow - kLavaNear) * warned / kTideWarning : kLavaLow;
}

static void Tide(OwBoss *b) {
  int near = b->spot[1] - kTideHigh;
  if (b->spot[0] == 0 || !b->spot[1]) b->spot[1] = 600;  // Not faster in her last third (420): in gold that took twice the time BALANCE 4.4 gives her.
  if (!b->spot[1] || (b->spot[0] < kTideFall && !b->attacks)) b->spot[0] = kTideFall;
  if (b->state == kBossBeaten && b->spot[0] > kTideFall) {  // It goes with her.
    if (b->spot[0] >= near) b->spot[0] = 0;
    else b->spot[0]--;
    return;
  }
  if (b->spot[0] == kTideFall && (b->state != kBossWalk || !OwBossThirds(b))) return;
  if (++b->spot[0] >= b->spot[1]) b->spot[0] = 0;
  int warned = b->spot[0] - near + kTideWarning;
  if (warned >= 0 && warned < kTideWarning && warned % 30 == 0) io_sound_ch3 = 35;
  if (b->spot[0] == near) io_sound_ch3 = 32;
}

// The ring rolls over the pipes and through the ledges.
static int RingBottom(const OwBossShot *s) {
  int d = abs((s->x - kPipeX + kPipeStep / 2) % kPipeStep - kPipeStep / 2);
  return kPipeTop + IntMax(0, 16 - 2 * (kPipeStep / 2 - d)) - 3 * IntMax(0, s->life - kRingLife + 8);
}

static void WendyRoom(void) {  // For the loaded player.
  OwBoss *b = Fight();
  OwBossShot *ring = &b->shot[0];
  int player = OwZonePlayer(SmwPlayerCtxLoaded()), x = (int16)player_xpos + 8, feet = (int16)player_ypos + 32, top = LavaTop(b);
  if (player_current_state || b->state == kBossBeaten) return;
  if (ring->life && ring->life < kRingLife - kRingLeaves && !(ring->hit >> player & 1) && abs(ring->x - x) < 12 && feet > RingBottom(ring) - 13 && feet - 24 < RingBottom(ring)) {
    ring->hit |= 1 << player;
    g_ring_hits = true;
    DamagePlayer_Hurt();
    g_ring_hits = false;
  }
  if (feet <= top + 2 || player_current_state || OwWears(&g_ow.inv[SmwPlayerCtxLoaded()], kOwItemEmberCloak)) return;
  int pipe = PipeAt(IntMax(0, IntMin(kPipes - 1, (x - kPipeX + kPipeStep / 2) / kPipeStep)));
  OwPlayerBurnt(kFallHp);
  if (player_current_state) return;
  player_yspeed = -80;  // Up and onto the nearest pipe.
  player_xspeed = pipe < x ? -20 : 20;
  player_in_air_flag = 36;
}

// Of the pipes that `count` of them leave alone, each `step` further, one is beside the first.
static bool NextFree(int pipe, int step, int count) {
  for (int i = count; i < kPipes; i++)
    if (abs((pipe + i * step) % kPipes - pipe) == 1) return true;
  return false;
}

static void WendyAppears(int k) {
  OwBoss *b = Fight();
  uint32_t r = OwHash3(g_ow.seed, b->kind, b->attacks);
  static const uint8_t kPoses[7] = {0, 1, 2, 3, 4, 6, 7};  // The ones that move at once.
  int players = 0, pipe = r % kPipes, step = 1 + (r >> 8) % (kPipes - 1), pose = kPoses[(r >> 16) % 7];
  for (int p = 0; p < kOwPlayers; p++) players += b->players >> p & 1;
  // From her second third on, one next to hers stays free: else the tide could leave her out of reach, and the fight too long.
  while (OwBossThirds(b) && !NextFree(pipe, step, players > 2 ? 4 : 3)) step = step % (kPipes - 1) + 1;
  for (int i = 0; i < (players > 2 ? 4 : 3); i++) {  // One pipe stays free.
    int j = i ? i - 1 : k;
    if (i) {
      spr_current_status[j] = 8;
      spr_spriteid[j] = kKoopaling;
      InitializeNormalSpriteRAMTables(j);
      spr_table1570[j] = i;
      spr_table00c2[j] = spr_table00c2[k];
    }
    SetSprXYPos(j, PipeAt((pipe + i * step) % kPipes) - 8, kPipeTop + 16);
    spr_table151c[j] = kRising;
    spr_table1528[j] = pose;
    sub_3CDDA(j, 0);
    spr_decrementing_table1540[j] = kPipeShake + kPipeRise;
  }
  b->attacks++;
  b->target = OwBossNextPlayer(OwBossAlive(b), b->target);
  io_sound_ch1 = 1;
}

bool OwArenaWendy(uint8_t k) {
  if (!Wendy()) return false;
  OwBoss *b = Fight();
  OwBossShot *ring = &b->shot[0];
  int timer = spr_decrementing_table1540[k];
  if (!spr_table1570[k]) {
    Tide(b);
    if (ring->life) ring->x += ring->vx * (1 + (g_ow.clock & 1)), ring->life--;  // 1.5 px.
    if (ring->x < 24 || ring->x > 232 || b->state != kBossWalk) ring->life = 0;
    if (b->step && spr_table151c[k] >= kHurt) b->step = 0;  // She drops it.
    if (b->step && ++b->step > kRingHold) {  // Even on her way down, so the warning always lasts as long.
      int x = GetSprXPos(k), to = OwArenaTarget(k);
      bool left = (int16)*(uint16 *)SmwPlayerCtxByte(to < 0 ? 0 : to, &player_xpos) < x;
      *ring = (OwBossShot){x + 8, left ? -1 : 1, kRingLife, 0, 0};
      b->step = 0;
      io_sound_ch3 = 6;
    }
    WendyRoom();
    for (int q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q)) WendyRoom();
  }
  if (spr_table151c[k] == kInPipe) {
    if (!timer) WendyAppears(k);
    return true;
  }
  if (spr_table151c[k] == kRising) {
    if (timer > kPipeRise) return true;
    if (CheckPlayerToNormalSpriteCollision(k) & 1) DamagePlayer_Hurt();
    spr_yspeed[k] = -8;
    UpdateNormalSpritePosition_Y(k);
    if (timer) return true;
    spr_table151c[k] = kOut;
    spr_decrementing_table1540[k] = kWendyOut;
    if (!spr_table1570[k])  // She holds up the ring, if it can roll along the ledges before the lava covers them.
      b->step = OwBossThirds(b) && b->attacks & 1 && !ring->life && b->spot[0] >= kTideFall && b->spot[0] + 140 < b->spot[1] - kTideHigh;
    return true;
  }
  if (spr_table151c[k] != kOut) return false;
  Spr029_KoopaKid_WendyLemmy_CheckMarioStomp(k);
  if (spr_table151c[k] != kOut) return true;
  if (!timer) {
    Spr029_KoopaKid_WendyLemmy_03CDCF(k);
    return true;
  }
  // Her bow moves at once; the dummies keep still first.
  bool still = timer > kWendyOut - kDummyStill;
  sub_3CDDA(k, !still ? timer : spr_table1570[k] || timer & 4 ? 0 : 20);
  return true;
}

int OwArenaLava(void) { return Wendy() ? LavaTop(Fight()) : 0; }

int OwArenaRing(int *x) {
  const OwBoss *b = Fight();
  int k = 0;
  *x = b->shot[0].x;
  if (b->shot[0].life) return RingBottom(&b->shot[0]);
  while (k < 12 && !((Is(k, kOut) || Is(k, kDucking)) && !spr_table1570[k])) k++;
  if (k == 12 || !b->step) return 0;
  *x = GetSprXPos(k) + 8;
  return GetSprYPos(k);
}

bool OwArenaShakes(int x) {
  for (int k = 0; k < 12; k++)
    if (Is(k, kRising) && spr_decrementing_table1540[k] > kPipeRise && abs(GetSprXPos(k) + 8 - x) < 16) return true;
  return false;
}

bool OwArenaStomp(uint8_t k) {
  return spr_table1570[k] || Struck(k, SmwPlayerCtxLoaded(), 2 * OwStompDamage(), false);  // BALANCE: doubled for bosses.
}

// ---- Iggy. The game's own code tilts the platform and walks, throws and falls.

bool OwArenaTilts(void) { return (misc_nmito_use_flag & 0xc0) == 0x80; }

bool OwArenaPlatform(int x, int y) { return CheckTiltingPlatformCollision(x, y).retval; }

bool OwArenaIggyThrows(uint8_t k) {
  const OwBoss *b = Fight();
  int wait = Larry() ? 96 : b->phase ? 72 : 128;
  if (b->state != kBossWalk || OwArenaHop() || ++spr_table1534[k] < wait) return false;
  spr_table1534[k] = 0;
  return true;
}

// ---- Larry. Phase 1 is Iggy's; then the bridge has its own swing.

bool OwArenaBridge(void) { return Larry(); }
bool OwArenaTwoBalls(void) { return Larry() && Fight()->phase; }

int OwArenaHop(void) {
  int left = Larry() ? Fight()->spot[kHop] : 0;
  return left * (kHopFrames - left) / 8;
}

static void Stomp(OwBoss *b, int side) {  // The bridge goes down on that side at once.
  b->spot[kTiltTo] = side * kFarTilt;
  b->spot[kTiltHold] = 0;
  b->spot[kSlam] = 1;
  io_sound_ch3 = 9;
}

static void LarryStomps(OwBoss *b) {
  int16_t *s = b->spot;
  int k = Koopaling();
  if (OwBossHolds(b) || k < 0 || !s[kBroken] || b->step) return;
  if (s[kHop]) {
    spr_table157c[k] = s[kHopSide] < 0;
    if (!--s[kHop]) Stomp(b, s[kHopSide]);
  } else if (++s[kIdle] >= kStompWait && !spr_decrementing_table1564[k] && !spr_decrementing_table154c[k]) {  // Hits don't put it off. Towards the player he looks at.
    s[kIdle] = 0;
    s[kHop] = kHopFrames;
    s[kHopSide] = spr_table157c[k] ? -1 : 1;
    io_sound_ch3 = 37;
    if (getenv("SMW_OW_LOG")) printf("ow arena f%u he jumps, side %d\n", g_ow.clock, s[kHopSide]), fflush(stdout);
  }
}

bool OwArenaTilt(void) {
  if (!Larry() || !Fight()->phase) return false;
  OwBoss *b = Fight();
  int16_t *s = b->spot;
  if (b->state != kBossWalk) return true;
  LarryStomps(b);
  if (!s[kTiltTo]) {  // On from where the game's own tilt is.
    s[kTiltTo] = counter_direction_to_tilt_platform & 1 ? kFarTilt : -kFarTilt;
    s[kTiltHold] = timer_wait_before_next_tilting_platform_phase;
  }
  if (s[kTiltHold]) {
    s[kTiltHold]--;
    return true;
  }
  if (!s[kSlam] && counter_global_frames & 1) return true;
  int at = misc_m7_rotation & 0x100 ? misc_m7_rotation - 0x200 : misc_m7_rotation, speed = s[kSlam] ? kSlamSpeed : 1;
  at += IntMax(-speed, IntMin(speed, s[kTiltTo] - at));
  misc_m7_rotation = at & 0x1ff;
  if (at != s[kTiltTo]) return true;
  int lean = s[kBroken] * kFarTilt;
  s[kSlam] = 0;
  s[kTiltHold] = lean && at == lean ? kLeanWait : kTiltWait;
  s[kTiltTo] = !lean ? -at : at == lean ? -s[kBroken] * kNearTilt : lean;
  return true;
}

static int ChainFrames(const OwBoss *b) { return kChainHang + kChainUp + (b->phase == 2 ? kSnapHang : 0) + kChainDrop + kClimbRun; }

static void LarryClimbs(int k) {
  OwBoss *b = Fight();
  int t = ChainFrames(b) - b->step--, side = spr_xpos_lo[k] < 128 ? -1 : 1;
  int top = kChainHang + kChainUp, drop = top + (b->phase == 2 ? kSnapHang : 0), run = drop + kChainDrop, up = 0;
  if (t < kChainHang) up = -IntMin(kChainLow, 4 * t) - (t >> 2 & 1);
  else if (t < top) up = (t - kChainHang) * (kChainTop + kChainLow) / kChainUp - kChainLow;
  else if (t < drop) up = kChainTop;
  else if (t < run) up = kChainTop - kChainTop * (t - drop) * (t - drop) / (kChainDrop * kChainDrop);
  else spr_xpos_lo[k] -= side;
  spr_table157c[k] = side > 0;
  spr_table1602[k] = t < kChainHang || (t >= top && t < run) ? 3 : t >> 2 & 1;
  if (t == top) io_sound_ch1 = 37;
  if (t == top && b->phase == 2) b->spot[kBroken] = side, io_sound_ch3 = 7;
  if (t == run && b->phase == 2) Stomp(b, side), b->spot[kIdle] = kStompWait - kClimbRun;  // The first one comes soon.
  PointU16 pt = Spr029_KoopaKid_IggyLarry_01FD50(k);
  pt.y -= up;
  Spr029_KoopaKid_IggyLarry_Draw(k, pt);
}

int OwArenaBroken(int *fall) {
  const OwBoss *b = Fight();
  int t = kClimbRun + kChainDrop + kSnapHang - b->step;
  *fall = b->step && t < 40 ? 1 + t * t / 8 : 0;
  return b->spot[kBroken];
}

int OwArenaHolds(int *x) {
  int k = Koopaling(), t = k < 0 ? 0 : spr_decrementing_table1564[k], n = 1 + OwArenaTwoBalls();
  if (!t || Fight()->state != kBossWalk || Fight()->step) return 0;
  *x = spr_xpos_lo[k] + 8;
  return t > 40 ? n : t > 10 ? n - 1 : 0;
}

bool OwArenaIggyClimbs(uint8_t k) {
  OwBoss *b = Fight();
  if (!b->step) return false;
  if (Larry()) {
    if (!flag_sprites_locked) LarryClimbs(k);
    return true;
  }
  int hang = --b->step - kClimbRun, side = spr_xpos_lo[k] < 128 ? 1 : -1;
  if (hang < 0) spr_xpos_lo[k] += side;
  uint8 y = spr_ypos_lo[k];
  if (hang > 0) spr_ypos_lo[k] += IntMin(hang, kClimbUp) + (hang > kClimbUp ? hang >> 2 & 1 : 0);
  spr_table157c[k] = side < 0;
  spr_table1602[k] = hang > 0 ? 3 : spr_table1602[k];
  Spr029_KoopaKid_IggyLarry_Draw(k, Spr029_KoopaKid_IggyLarry_01FD50(k));
  spr_ypos_lo[k] = y;
  if (hang == 0) io_sound_ch1 = 37;  // Angrier.
  return true;
}

static void Pushed(int k, int slot, bool stomp) {
  OwBoss *b = Fight();
  int player = OwZonePlayer(slot), frames = OwBossPush(b, stomp);
  if (b->state != kBossWalk || b->step || b->hit_wait[player] || OwArenaHop()) return;  // Nothing to push against in the air.
  b->hit_wait[player] = kBossHitWait;
  b->flash = 8;
  b->target = player;
  if (spr_decrementing_table154c[k] < frames) spr_decrementing_table154c[k] = frames;
  spr_decrementing_table1564[k] = 0;
  io_sound_ch3 = 40;
  if (getenv("SMW_OW_LOG"))
    printf("ow arena f%u p%d pushes for %d frames at %d, rotation %d\n", g_ow.clock, player, frames, spr_xpos_lo[k], misc_m7_rotation), fflush(stdout);
}

static void TouchIggy(int k, int x, int y) {
  OwBoss *b = Fight();
  int slot = SmwPlayerCtxLoaded(), player = OwZonePlayer(slot);
  if (player_current_state || b->calm[player] || abs((int16)player_xpos + 8 - x) >= 14 || (int16)player_ypos + 30 <= y - 16 ||
      (int16)player_ypos + 16 >= y - 4)
    return;
  b->calm[player] = 8;
  if (!player_in_air_flag) {
    DamagePlayer_Hurt();
    return;
  }
  Pushed(k, slot, true);
  BoostMarioSpeed();
  uint8 sx = spr_xpos_lo[k], sy = spr_ypos_lo[k];
  spr_xpos_lo[k] = x - 8, spr_ypos_lo[k] = y - 16;
  SpawnContactEffectFromAbove(k);
  spr_xpos_lo[k] = sx, spr_ypos_lo[k] = sy;
}

void OwArenaIggy(uint8_t k, int x, int y) {
  OwBoss *b = Fight();
  if (b->state == kBossWalk && (spr_xpos_lo[k] < kEdgeLeft || spr_xpos_lo[k] >= kEdgeRight)) {
    spr_decrementing_table154c[k] = 0;
    if (++b->phase < kOwBossDefs[b->kind].falls) {  // He has the rim.
      spr_xpos_lo[k] = spr_xpos_lo[k] < 128 ? kEdgeLeft : kEdgeRight - 1;
      b->step = Larry() ? ChainFrames(b) : kClimbHang + kClimbRun;
    } else {
      b->phase--;
      spr_xpos_lo[k] = x, spr_ypos_lo[k] = y;
      ++spr_table160e[k];
      OwBossRoomWon(b, b->target);
    }
    if (getenv("SMW_OW_LOG"))
      printf("ow arena f%u he goes over%s\n", g_ow.clock, b->step ? "" : ", key given"), fflush(stdout);
    return;
  }
  TouchIggy(k, x, y);
  for (int q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q)) TouchIggy(k, x, y);
}

// ---- The halls of Morton, Roy and Ludwig.

bool OwArenaScrolls(void) { return g_ow.arena && Fight()->kind == kOwBossLudwig; }

int OwArenaTarget(uint8_t k) {
  if (!(Hall() || Wendy()) || spr_spriteid[k] != kKoopaling || spr_table00c2[k] == kMorton) return -1;
  for (int s = 0; s < OwZoneSlots(); s++)
    if (OwZonePlayer(s) == Fight()->target && !(Fight()->dead >> Fight()->target & 1)) return s;
  return -1;
}

static void AttackDone(void) {  // The next one is for the next player.
  OwBoss *b = Fight();
  b->attacks++;
  b->target = OwBossNextPlayer(OwBossAlive(b), b->target);
}

static bool RoyMoves(int k) {
  int side = spr_xpos_lo[k] < 128 ? 1 : -1;
  if (spr_table1528[k] == kKick) {
    bool right = (int8)spr_xspeed[k] > 0;
    UpdateNormalSpritePosition_X(k);
    misc_m7_rotation = (misc_m7_rotation + (spr_table157c[k] ? 5 : -5)) & 0x1ff;
    if (right ? spr_xpos_lo[k] >= spr_table160e[k] : spr_xpos_lo[k] <= spr_table1534[k]) {  // On the other wall: half a turn, downwards.
      misc_m7_rotation = (misc_m7_rotation + 0x40) & 0x180;
      spr_table1594[k] ^= 2;
      spr_table1528[k] = 0;
      io_sound_ch1 = 1;
      AttackDone();
    }
    return true;
  }
  if (spr_table1528[k] && !spr_decrementing_table1540[k] && spr_yspeed[k] & 0x80) {
    UpdateNormalSpritePosition_X(k);
    UpdateNormalSpritePosition_Y(k);
    spr_yspeed[k] += 3;
    return true;
  }
  // Up a wall in his last third, every other attack.
  if (spr_table1528[k] || spr_table1626[k] < 2 || !(Fight()->attacks & 1) || spr_table1594[k] != 1 || misc_m7_rotation & 0x7f ||
      spr_ypos_lo[k] > kKickY || spr_ypos_lo[k] < kKickY - 8)
    return false;
  spr_table1528[k] = kKick;
  spr_xspeed[k] = side * kKickSpeed;
  spr_table1602[k] = 5;
  Fight()->step = kKickWarning;
  io_sound_ch3 = 37;
  return true;
}

bool OwArenaHallHolds(uint8_t k) {
  OwBoss *b = Fight();
  if (b->state == kBossIntro) return true;
  if (!b->step) return spr_table00c2[k] == kRoy && RoyMoves(k);
  b->step--;
  return true;
}

static bool Below(int k) { return abs((int16)player_xpos - GetSprXPos(k)) < 16; }

bool OwArenaHallDrops(uint8_t k) {
  bool below = Below(k);
  for (int q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q)) below |= Below(k);
  if (!below || spr_decrementing_table1558[k]) return false;  // The wait after a feint.
  OwBoss *b = Fight();
  b->step = kDropWarning;
  if (spr_table00c2[k] == kRoy) {
    b->step = kRoyWarning;
    // spr_table1570: his last one was a feint, or the first of two drops.
    if (spr_table1626[k] == 1 && !spr_table1570[k] && OwHash3(g_ow.seed, b->kind, b->attacks) & 1) {
      spr_table1570[k] = 1;
      spr_decrementing_table1558[k] = kFeintWait;
      return false;
    }
    spr_table1570[k] = 0;
  }
  io_sound_ch3 = 37;
  return true;
}

static void Stun(void) {
  if (!player_in_air_flag) timer_stun_player = kDropStun;
}

int OwArenaHallLands(uint8_t k) {
  OwBoss *b = Fight();
  memset(b->open_hits, 0, sizeof(b->open_hits));
  Stun();
  for (int q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q)) Stun();
  if (spr_table00c2[k] == kRoy) {
    if (spr_table1626[k] == 2 && !spr_table1570[k]) {  // Back up, and down on where his target is now.
      int to = IntMax(spr_table1534[k], IntMin(spr_table160e[k], (int16)player_xpos));
      spr_table1570[k] = 1;
      spr_xspeed[k] = IntMax(-40, IntMin(40, (to - GetSprXPos(k)) / 2));  // 32 frames up.
      spr_yspeed[k] = -kSpringUp;
      return 0;
    }
    spr_table1570[k] = 0;
    AttackDone();
  }
  return kDropOpen;
}

// His stock movements with a warning before the spin, a slow fireball in every four, and one spin more in his last third.
bool OwArenaLudwig(uint8_t k) {
  OwBoss *b = Fight();
  if (!Ludwig(k)) return false;
  if (b->state == kBossIntro) {
    spr_decrementing_table1540[k] = 255;
    spr_table1602[k] = 3;
    return true;
  }
  if (b->step) {
    spr_table1602[k] = 0x1b;
    if (!--b->step) spr_decrementing_table1540[k] = 255;
    return true;
  }
  int was = spr_table1528[k], timer = spr_decrementing_table1540[k], x = (int16)GetSprXPos(k);
  int left = IntMax(kHallLeft, mirror_current_layer1_xpos + 24), right = IntMin(kHallRight, mirror_current_layer1_xpos + 232);
  if (was == kFire && timer && (x < left - 16 || x > right + 16)) {  // The players' view has left him: he doesn't fire out of nowhere.
    spr_decrementing_table1540[k]++;
    return true;
  }
  if (was == kSpin && !timer && spr_table1570[k]) {  // The spin after the leap ends the round.
    spr_table1570[k] = spr_table1528[k] = kFire;
    spr_decrementing_table1540[k] = 255;
  } else {
    Spr029_KoopaKid_MortonRoyLudwig_ProcessLudwigsAttacks(k);
  }
  int to = (int16)GetSprXPos(k);  // Nor does he leave it himself.
  if (to < x ? to < left : to > x && to > right) SetSprXPos(k, x), spr_xspeed[k] = 0;
  if (was == kFire && spr_table1626[k] && timer == 64 + 46)  // The third of the four.
    for (int i = 0; i < 5; i++)
      if (spr_spriteid[i] == kLudwigFire && spr_decrementing_table1540[i] == 48)
        spr_xspeed[i] = (int8)spr_xspeed[i] < 0 ? -kSlowFire : kSlowFire;
  if (spr_table1528[k] == was) return true;
  AttackDone();
  if (was == kLeap && spr_table1626[k] == 2) spr_table1528[k] = kSpin, spr_table1570[k] = 1;
  if (spr_table1528[k] == kSpin) b->step = kSpinWarning, spr_xspeed[k] = 0, io_sound_ch3 = 37;
  if (spr_table1528[k] == kLeap) spr_table160e[k] = x < (kHallLeft + kHallRight) / 2 ? 20 : -20;  // Inwards, never onto someone at the wall.
  if (spr_table1528[k] == kFire) memset(b->open_hits, 0, sizeof(b->open_hits)), spr_xspeed[k] = 0;
  return true;
}

// Full damage while he is down, half otherwise, none in Ludwig's shell. A lost third is one of the three hits the stock boss counts: he falls
// off whatever he walks on and lies there.
static void HallStruck(int k, int slot, int damage, bool bomb) {
  OwBoss *b = Fight();
  bool down = HallDown(k);
  if (InShell(k)) return;
  if (damage && !down) damage = IntMax(1, damage / 2);
  if (spr_table151c[k] != 2 || !OwBossRoomHit(b, OwZonePlayer(slot), damage, bomb)) return;
  if (OwBossThirds(b) > spr_table1626[k]) {
    spr_table1626[k] = OwBossThirds(b) - 1;  // His hurt state adds the last one.
    b->step = spr_table1528[k] = spr_table1570[k] = misc_m7_rotation = 0;
    spr_table157c[k] = CheckPlayerPositionRelativeToSprite_Bank01_X(k);
    spr_table1594[k] = 2 * spr_table157c[k] ^ 2;  // On the floor.
    Spr029_KoopaKid_MortonRoyLudwig_Struck(k);
    return;
  }
  int alive = OwBossAlive(b), hit = 0;
  for (int p = 0; p < kOwPlayers; p++) hit |= (b->open_hits[p] >= 2) << p;
  if (down && !(alive & ~hit) && spr_decrementing_table1540[k] > kDropUp) spr_decrementing_table1540[k] = kDropUp;
}

static void TouchHall(int k) {
  OwBoss *b = Fight();
  int slot = SmwPlayerCtxLoaded(), player = OwZonePlayer(slot);
  CollInfo ci;
  StandardSpriteToSpriteCollisionChecks_GetMarioClipping(&ci);
  int x = (int16)(ci.r0 | ci.r8 << 8), y = (int16)(ci.r1 | ci.r9 << 8), sx = GetSprXPos(k) - 8, sy = GetSprYPos(k) + 8;
  if (player_current_state || b->calm[player] || x >= sx + 16 || x + ci.r2 <= sx || y >= sy + 16 || y + ci.r3 <= sy) return;
  b->calm[player] = 8;
  bool wall = spr_table1594[k] & 1, above = !(player_yspeed & 0x80) && (int16)player_ypos + 8 < (int16)GetSprYPos(k);
  if (!player_in_air_flag || (HallFalls(k) && !(InShell(k) && above)) || wall) DamagePlayer_Hurt();
  if (!player_in_air_flag || player_current_state) return;
  if (wall) {
    sub_1D334(k);
  } else if (HallFalls(k) || InShell(k) || !above) {
    sub_1D31E(k);
  } else {
    Spr029_KoopaKid_MortonRoyLudwig_01D351(k);
    player_yspeed = -48;
    io_sound_ch1 = 2;
    HallStruck(k, slot, 2 * OwStompDamage(), false);  // BALANCE: doubled for bosses.
  }
}

void OwArenaHall(uint8_t k) {
  if (spr_table151c[k] != 2) return;
  TouchHall(k);
  for (int q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q)) TouchHall(k);
}

bool OwArenaHallWarning(int *x, int *y) {
  if (!g_ow.arena || !Hall() || Fight()->state != kBossWalk || !Fight()->step) return false;
  int k = Koopaling();
  // The drop and Ludwig's spin both use attack 1. Exclude Roy's feint (walking) and wall kick.
  if (k < 0 || spr_table1528[k] != 1) return false;
  *x = GetSprXPos(k);
  *y = GetSprYPos(k) + 16;
  return true;
}

void OwArenaHallDraw(void) {
  const OwBoss *b = Fight();
  if (b->step) mirror_m7_xpos += (b->step & 2) - 1;
  if (b->flash & 2) mirror_m7_xpos += 256;  // A blink.
}

// ---- Bowser. The game's own code flies, drops, burns, bounces and breaks down.

bool OwArenaRoof(void) { return Bowser(); }
int OwArenaCarHits(void) { return Fight()->hp_max / 3; }
int OwArenaCarQuick(void) { return Fight()->again; }
int OwArenaCarWait(void) { return Fight()->hp_max > 6 ? 60 : 84; }

static int Car(void) {  // Or -1.
  for (int k = 0; k < 12; k++)
    if (spr_current_status[k] == 8 && spr_spriteid[k] == kCar) return k;
  return -1;
}

int OwArenaFood(int i, int *x, int *y) {
  const OwBossShot *f = &Fight()->shot[i];
  int t = IntMin(kFoodAir, 255 - f->life);
  *x = kFriendX - 12 + (f->x - kFriendX + 12) * t / kFoodAir;
  *y = kRoofY - 20 + 20 * t / kFoodAir - 56 * 4 * t * (kFoodAir - t) / (kFoodAir * kFoodAir);
  return f->life ? f->pad : 0;
}

// He throws where the stock car threw a mushroom: while it hangs there with nobody in it. One thing for each living player.
static void Friend(OwBoss *b) {
  int k = Car(), n = 0;
  if (b->step && ++b->step > kFriendGone) b->step = 0;
  if (!b->step && k >= 0 && spr_table151c[k] == 2 && spr_decrementing_table1540[k] >= 0xf0) b->step = 1, b->spots = 0;  // spots: who has eaten.
  for (int s = 0; s < OwZoneSlots(); s++) {
    int player = OwZonePlayer(s), x = (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_xpos) + 8, feet = (int16)*(uint16 *)SmwPlayerCtxByte(s, &player_ypos) + 32;
    if (!(OwBossAlive(b) >> player & 1)) continue;
    if (b->step == kFriendThrow + 12 * n++) {
      int item = b->spot[kFriendLevel] >= kLevelFriend ? 116 : 115;  // A pie, or the guide's stew.
      if (b->spot[kFriendLevel] == kLevelBest && g_ow.inv[s].equip < kOwItemCape) item = kOwItemFlower;
      b->shot[player % kFoods] = (OwBossShot){IntMax(20, IntMin(200, x)), 0, 255, 0, item};  // shortcut: with eight on the roof the last throw replaces the first, 84 frames old; a free slot each if that is ever missed.
      io_sound_ch1 = 37;
    }
    for (int i = 0; i < kFoods && !(b->spots >> player & 1); i++) {
      int fx, fy, item = OwArenaFood(i, &fx, &fy);
      if (!item || b->shot[i].life > 255 - kFoodAir / 2 || abs(fx - x) > 14 || fy < feet - 34 || fy > feet + 8) continue;
      g_ow.hp[s].hp = IntMin(OwHpMax(&g_ow.hp[s]), g_ow.hp[s].hp + (item == kOwItemFlower ? 10 : OwFoodHeal(item)));
      OwInv *v = &g_ow.inv[s];  // The flower is worn at once, over nothing or a mushroom.
      if (item == kOwItemFlower && v->equip < kOwItemCape && (!v->equip || OwInvAdd(v, v->equip))) v->equip = item;
      b->shot[i].life = 0;
      b->spots |= 1 << player;
      io_sound_ch1 = 10;
      if (getenv("SMW_OW_LOG")) printf("ow food f%u p%d eats %d, hp %d\n", g_ow.clock, player, item, g_ow.hp[s].hp), fflush(stdout);
    }
  }
  for (int i = 0; i < kFoods; i++)
    if (b->shot[i].life && (b->shot[i].life > 255 - kFoodAir || g_ow.clock & 1)) b->shot[i].life--;  // On the ground it keeps twice as long.
}

// Whoever sees the ending wakes in the street of the first village, and is saved there from the frame of the win on.
static void HomeFromRoof(void) {
  OwVillage v = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16));
  int mid = (v.left + v.right) / 2;
  g_ow.arena_x = mid, g_ow.arena_floor = v.floor;
  for (int d = 0; d <= v.right - v.left; d++) {
    int x = mid + (d & 1 ? -d / 2 - 1 : d / 2);
    if (OwPassable(OwWorldTile(&g_ow.edits, g_ow.seed, x, v.floor)) || !OwPassable(OwWorldTile(&g_ow.edits, g_ow.seed, x, v.floor - 1)) ||
        !OwPassable(OwWorldTile(&g_ow.edits, g_ow.seed, x, v.floor - 2))) continue;
    g_ow.arena_x = x;
    return;
  }
}

static void RoofStep(OwBoss *b) {
  if (b->stronghold == kOwBowser && b->state == kBossBeaten && !b->again && g_ow.arena_x == b->arena.lantern) HomeFromRoof();
  int ending = OwBossEnding(b);
  for (int k = 0; k < 12 && ending; k++)
    if (k != Car()) spr_current_status[k] = 0;  // The car is nearly gone, and draws the floor too.
  for (int s = 0; s < OwZoneSlots() && ending == 1; s++) OwHpFill(&g_ow.hp[s]);
  for (int j = 0; j < 2; j++)
    if (spr_current_status[j] == 8) spr_table1534[j] = 0;  // Awake again.
  b->phase = IntMin(2, 3 * (b->hp_max - b->hp) / b->hp_max);
  if (b->shot[7].life) b->shot[7].life--;
  Friend(b);
}

// Stock: under the top one is the car's body, which only pushes; Bowser himself and the propeller hurt.
static void TouchCar(int k) {
  OwBoss *b = Fight();
  int player = OwZonePlayer(SmwPlayerCtxLoaded());
  for (int box = 0; box < 3; box++) {
    CollInfo ci;
    if (player_current_state || (!box && b->calm[player])) return;
    spr_property_bits1662[k] = kCarBox + box;
    StandardSpriteToSpriteCollisionChecks_GetMarioClipping(&ci);
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
    if (!StandardSpriteToSpriteCollisionChecks_CheckContact(&ci)) continue;
    b->calm[player] = 32;
    if (box) {
      DamagePlayer_Hurt();
    } else {
      bool right = (int16)(player_xpos - GetSprXPos(k)) >= 0;
      player_yspeed = 0;
      player_xspeed = (right ? 1 : -1) * (bowserbattle_var14b6 | bowserbattle_var14b1 ? 16 : 64);
      io_sound_ch1 = 1;
    }
  }
}

void OwArenaCar(uint8_t k) {
  TouchCar(k);
  for (int q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q)) TouchCar(k);
}

bool OwArenaCarHit(uint8_t j) {
  OwBoss *b = Fight();
  int player = spr_table1534[j] - 1;
  if (player < 0) return false;
  if (!(OwBossAlive(b) >> player & 1)) player = OwBossNextPlayer(OwBossAlive(b), player);
  b->hit_wait[player] = 0;
  return OwBossRoomHit(b, player, 1, false);
}

static bool RoofToolHit(int slot, int x, int y, int w, int h) {
  OwBoss *b = Fight();
  int k = Car(), player = OwZonePlayer(slot);
  bool touched = false;
  for (int j = 0; j < 2; j++) {
    int sx = GetSprXPos(j), sy = GetSprYPos(j);
    if (spr_current_status[j] != 8 || spr_spriteid[j] != kMechakoopa || sx >= x + w || sx + 16 <= x || sy >= y + h || sy + 16 <= y) continue;
    CheckPlayerToNormalSpriteColl_SetStunnedTimer(j);
    spr_xspeed[j] = 0, spr_yspeed[j] = -32;
    io_sound_ch1 = 3;
    touched = true;
  }
  if (k < 0 || spr_table151c[k] < kCarFights) return touched;
  int sx = GetSprXPos(k) - 12, sy = GetSprYPos(k) + 4;
  if (sx >= x + w || sx + 56 <= x || sy >= y + h || sy + 92 <= y) return touched;
  if (!b->hit_wait[player]) {
    b->hit_wait[player] = kBossHitWait;
    b->shot[7] = (OwBossShot){IntMax(sx, IntMin(sx + 56, x + w / 2)), 0, 10, 0, IntMax(sy, IntMin(sy + 92, y + h / 2))};  // A spark: hit is unused, pad its y.
    io_sound_ch1 = 1;
  }
  return true;
}

void OwArenaCarFlies(int far) {
  if (far >= 0x60) OwBossRoomOver(Fight(), OwZonePlayer(0));
}

bool OwArenaToolHit(int slot, uint8_t item, int damage, int x, int y, int w, int h) {
  bool touched = false, frost = item == kOwItemFrostBomb || item == kOwItemIceFlower;
  if (Bowser()) return RoofToolHit(slot, x, y, w, h);
  if (Hall()) {
    int k = Koopaling();
    for (int i = 0; i < 5; i++) {  // Fire and cape put out Ludwig's fireballs.
      int dx = GetSprXPos(i) - x, dy = GetSprYPos(i) - y;
      if (spr_current_status[i] != 8 || spr_spriteid[i] != kLudwigFire || (item != kOwItemFlower && item != kOwItemIceFlower && item != kOwItemCape) ||
          dx >= w || dx <= -16 || dy >= h || dy <= -16)
        continue;
      spr_current_status[i] = 4;  // A puff.
      spr_decrementing_table1540[i] = 31;
      io_sound_ch1 = 1;
      if (item != kOwItemCape) return true;
    }
    if (k < 0 || spr_table151c[k] >= 3) return false;
    int sx = GetSprXPos(k) - 12, sy = GetSprYPos(k) + 4;
    if (sx >= x + w || sx + 24 <= x || sy >= y + h || sy + 24 <= y) return false;
    if (frost) OwBossFrost(Fight());
    HallStruck(k, slot, damage, item == kOwItemBomb);
    return true;
  }
  if (OwArenaTilts()) {
    int k = Koopaling();
    if (k < 0 || spr_table160e[k]) return false;
    int sx, sy;
    IggyAt(k, &sx, &sy);
    sx -= 8, sy -= 24;
    if (sx >= x + w || sx + 16 <= x || sy >= y + h || sy + 24 <= y) return false;
    if (frost) OwBossFrost(Fight());
    if (item != kOwItemFrostBomb) Pushed(k, slot, false);
    return true;
  }
  if (Wendy() && item == kOwItemFlower) damage = IntMax(1, damage / 2);  // Fire doesn't impress her.
  for (int k = 0; k < 12; k++) {
    CollInfo ci;
    if (!Is(k, kOut)) continue;
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
    int sx = (int16)(ci.r4 | ci.r10 << 8), sy = (int16)(ci.r5 | ci.r11 << 8);
    if (sx >= x + w || sx + ci.r6 <= x || sy >= y + h || sy + ci.r7 <= y) continue;
    touched = true;
    if (frost && !spr_table1570[k]) OwBossFrost(Fight());
    if (item == kOwItemFrostBomb) continue;  // It only chills.
    if (spr_table1570[k] || Struck(k, slot, damage, item == kOwItemBomb))
      Spr029_KoopaKid_WendyLemmy_Struck(k);
  }
  return touched;
}

// shortcut: frost does not slow Iggy's and Larry's climb back up, which is no opening; hold OwArenaIggyClimbs too if it ever should.
bool OwArenaHeld(uint8_t k) {
  return g_ow.arena && OwBossHolds(Fight()) && spr_current_status[k] == 8 && spr_spriteid[k] == kKoopaling && !(OwArenaTilts() && Fight()->step);
}

bool OwArenaChilled(int *x, int *feet, int *color) {
  if (!g_ow.arena || !OwBossSlowed(Fight())) return false;
  for (int k = 0; k < 12; k++) {
    if (spr_current_status[k] != 8 || spr_spriteid[k] != kKoopaling || spr_table1570[k] * !(Hall() || OwArenaTilts())) continue;  // No dummy.
    if (OwArenaTilts()) IggyAt(k, x, feet);
    else *x = GetSprXPos(k) + (Hall() ? 0 : 8), *feet = GetSprYPos(k) + 32;
    *color = OwArenaTilts() || Hall() ? 1 : 0x90;  // His first: on the pipes he is a sprite, else the mode 7 picture.
    return true;
  }
  return false;
}

bool OwArenaBlink(uint8_t k) { return !spr_table1570[k] && Fight()->flash & 2; }

// Jumps on his head from the high side, or fights beside him there, and jumps the balls.
static uint32_t IggyPad(int slot, int x, int y, bool air, unsigned tick, bool blade, bool power) {
  enum { kRight = 0x80, kLeft = 0x40, kJump = 1 };
  static bool held;
  int k = Koopaling(), high = HIBYTE(misc_m7_rotation) ? 1 : -1, to = 128 + high * 24;
  uint32_t pad = 0;
  bool jump = false;
  if (k >= 0 && Fight()->state == kBossWalk && !Fight()->step) {
    int bx, by;
    IggyAt(k, &bx, &by);
    if (blade || power) {
      to = bx + high * 28;
      if (abs(x - to) < 12 && abs(y - by) < 40) pad = tick % 8 == 2 ? power ? kPadPower : kPadBreak : high > 0 ? kLeft : kRight, to = x;
    } else {
      to = air && y < by - 8 ? bx : bx + high * 32;
      jump = air ? (int8)*SmwPlayerCtxByte(slot, &player_yspeed) < 0 : abs(x - to) < 10;
    }
  }
  if (Larry() && k >= 0) {
    const int16_t *s = Fight()->spot;
    int bx = spr_xpos_lo[k] + 8, by;
    if (!Fight()->step) IggyAt(k, &bx, &by);
    if (Fight()->step || bx + high * 28 < 48 || bx + high * 28 > 208)  // No room above him: wait for the bridge to turn.
      to = bx < 128 ? IntMax(bx + 70, 150) : IntMin(bx - 70, 106), jump = false, pad = 0;
    if (s[kHop]) to = 128 - s[kHopSide] * 50, jump = !air || held, pad = 0;  // To the side that will be up.
    to = IntMax(50, IntMin(206, to));
  }
  for (int i = 0; i < 12; i++) {
    int d = GetSprXPos(i) + 8 - x;
    if (spr_current_status[i] == 8 && spr_spriteid[i] == kIggyBall && abs(d) < 44) jump = !air || held;
  }
  if (jump && !air && held) jump = false;
  held = jump;
  if (to < x - 4 && !(pad & kRight)) pad |= kLeft;
  if (to > x + 4 && !(pad & kLeft)) pad |= kRight;
  return pad | (jump ? kJump : 0);
}

// Baits the drop, steps aside, jumps the landing and strikes while he is down. Walks away from him or over him on the floor.
// reach: how far from him to use the tool, 0 = stomp.
static uint32_t HallPad(int x, int y, bool air, unsigned tick, int reach, bool power) {
  enum { kRight = 0x80, kLeft = 0x40, kJump = 1 };
  static int held;  // Frames.
  int k = Koopaling(), to = 128;
  uint32_t pad = 0;
  bool jump = false;
  if (k >= 0 && spr_table151c[k] == 2 && Fight()->state == kBossWalk) {
    int bx = GetSprXPos(k), by = GetSprYPos(k) + 16, side = x < bx ? -1 : 1;
    bool ludwig = Ludwig(k);
    int left = ludwig ? kHallLeft : spr_table1534[k], right = ludwig ? kHallRight : spr_table160e[k];
    int gap = IntMax(34, reach);
    if (bx < left + gap) side = 1;
    if (bx > right - gap + 2) side = -1;
    if (HallDown(k)) {
      if (reach) {
        to = bx + side * reach;
        if (abs(x - to) < 10 && !(air && reach > 34)) pad = tick % 8 == 2 ? power ? kPadPower : kPadBreak : side > 0 ? kLeft : kRight, to = x;
      } else {
        to = air && y < by ? bx : bx + side * 30;
        jump = air || abs(x - to) < 12;
      }
    } else if (ludwig && spr_table1528[k] == kSpin) {
      int speed = (int8)spr_xspeed[k];  // Over the shell, or on top of it: that bounces.
      to = air && (y < by - 30 || abs(x - bx) < 14) ? bx : Fight()->step ? x < bx ? bx - 60 : bx + 60 : x < bx ? x - 9 : x + 9;
      jump = air ? held : !Fight()->step && speed * (x - bx) > 0 && abs(x - bx) < 20 + abs(speed) * 5 / 4;
    } else if (ludwig) {
      to = by > 100 ? bx + side * 60 : bx + ((int8)spr_xspeed[k] < 0 ? 60 : -60);  // Under his arc.
    } else if (spr_table1528[k]) {
      to = bx + side * gap;
      jump = spr_table1528[k] != kKick && !Fight()->step && by > 88;
    } else if (by < 80) {
      to = bx;
    } else {
      to = x > left + 18 && x < right - 16 ? x + side * 20 : 128;  // Back off; with the wall behind, over him.
      jump = air || (to == 128 && abs(bx - x) < 44 && by > 130);
    }
  }
  for (int i = 0; i < 5; i++) {
    int d = GetSprXPos(i) + 8 - x;
    if (spr_current_status[i] == 8 && spr_spriteid[i] == kLudwigFire && spr_decrementing_table1540[i] < 16 &&
        (int8)spr_xspeed[i] * d < 0 && abs(d) < 48) jump = !air || held;
  }
  if (jump && !air && held > 3) jump = false;
  held = jump ? held + 1 : 0;
  if (to < x - 4 && !(pad & kRight)) pad |= kLeft;
  if (to > x + 4 && !(pad & kLeft)) pad |= kRight;
  return pad | (jump ? kJump : 0);
}

// SMW_OW_SCRIPT with SMW_OW_ARENA=lemmy. 70: go in and win. 71: lose the first fight on purpose, then win. 72: walk
// outside meanwhile. 73: go in, fight for 10 seconds, leave with "go home". 76-79: the same with SMW_OW_ARENA=iggy;
// 140: never fights back. 78 with SMW_OW_EQUIP=133 puts the bounce cap down and jumps on it. 80-83: SMW_OW_ARENA=morton. 100-103: SMW_OW_ARENA=ludwig or roy; 104: 100 with stomps only. 74, 75, 84, 85: only
// the fight, for OwFortScript.
static bool PipesBlock(int taken, int x, int to) {
  for (int i = 0; i < kPipes; i++)
    if ((taken >> i & 1) && abs(PipeAt(i) - x) > 18 && (PipeAt(i) - x) * (PipeAt(i) - to) < 0) return true;
  return false;
}

// Frames until something meets a player who walks, hops (speed -80) or steers to a place. 99: nothing soon. taken: pipes with someone on them.
static int WendySafe(int x, int y, int to, int speed, int taken, int rise) {  // rise: frames until those on the taken pipes are up.
  bool hop = speed, wet = OwArenaLava() < kLavaLow - 4;
  int held_x, held = Fight()->step ? kRingHold - Fight()->step : 0;  // Frames until she lets go of her ring.
  OwArenaRing(&held_x);
  const OwBossShot *ring = &Fight()->shot[0];
  for (int t = 0, py = y; t <= (hop ? 56 : 32); t += 2) {
    int px = to < x ? IntMax(to, x - t * 5 / 4) : IntMin(to, x + t * 5 / 4);
    if (hop) py = IntMin(IntMax(y, kPipeTop), py + speed / 8), speed += speed < 0 ? 6 : 12;  // Held on the way up.
    if (t >= 8 && py > kPipeTop - 4 && wet && abs((px - kPipeX + kPipeStep / 2) % kPipeStep - kPipeStep / 2) > 18) return t;
    for (int i = 5; i <= 7; i += 2) {
      int fx = GetSprXPos(i) + 8 + (int8)spr_xspeed[i] * t / 16, fy = GetSprYPos(i) + 16 + (int8)spr_yspeed[i] * t / 16;
      int floor = abs((fx - kPipeX + kPipeStep / 2) % kPipeStep - kPipeStep / 2) < 16 ? kPipeTop : kLedgeTop;
      if (fy > floor) fy = 2 * floor - fy;
      if (spr_current_status[i] == 8 && spr_spriteid[i] == kLooseFire && abs(fx - px) < 17 && fy > py - 32 && fy - 15 < py) return t;
    }
    int rx = ring->x + ring->vx * t * 3 / 2;
    if (held && t > held + kRingLeaves) rx = held_x + (held_x < x ? 1 : -1) * (t - held) * 3 / 2;
    if ((ring->life || (held && t > held + kRingLeaves)) && abs(rx - px) < ((rx > ring->x || (held && rx > held_x)) == (to > x) && abs(to - x) > 6 ? 28 : 15) && py > kPipeTop - 15) return t;
    for (int i = 0; i < kPipes; i++)
      if ((taken >> i & 1) && abs(PipeAt(i) - px) < 20 && rise - t < 52 && py > kPipeTop - 30) return t;
  }
  return 99;
}

// Wendy's: stays on pipes nobody comes out of, and strikes from the ledge or pipe beside her.
static uint32_t WendyPad(int slot, int x, int y, bool air, unsigned tick, int reach, bool power, bool camps) {
  enum { kRight = 0x80, kLeft = 0x40, kJump = 1 };
  static int held;
  static bool full;
  const OwBoss *b = Fight();
  int k = -1, taken = 0, to = x, best = 999;
  bool dodge = false, jump = false, wet = OwArenaLava() < kLavaLow - 4, near = false;
  uint32_t pad = 0;
  for (int i = 0; i < 12; i++) {
    if (spr_current_status[i] != 8 || spr_spriteid[i] != kKoopaling) continue;
    if (!spr_table1570[i]) k = i;
    if (spr_table151c[i] == kRising || spr_table151c[i] == kOut) taken |= 1 << (GetSprXPos(i) + 8 - kPipeX) / kPipeStep;
  }
  if (k < 0) return 0;
  int state = spr_table151c[k], bx = GetSprXPos(k) + 8, by = GetSprYPos(k) + 8, home = (bx - kPipeX) / kPipeStep;
  bool ready = (state == kRising || state == kOut) && !b->open_hits[OwZonePlayer(slot)];
  if (camps) {  // Never leaves its pipe, and strikes whoever is beside it.
    to = PipeAt(2);
    if (ready && state == kOut && abs(bx - x) < 60) pad = tick % 8 == 2 ? kPadBreak : bx < x ? kLeft : kRight;
  } else if (ready) {
    for (int side = -1; side <= 1; side += 2) {
      int beside = home + side;
      if (beside < 0 || beside >= kPipes) continue;
      bool pipe = !(taken >> beside & 1);
      bool late = OwArenaLava() < kLavaNear + 24;
      if ((late || reach > 40) && !pipe) continue;
      int at = bx + side * (reach > 40 ? 58 : late ? 38 : 24);
      if ((state == kOut || spr_decrementing_table1540[k] - 48 < abs(at - x) * 4 / 5) && PipesBlock(taken, x, at)) continue;  // Else there's time to pass.
      if (abs(at - x) < best) best = abs(at - x), to = at, near = true;
    }
    if (near && state == kOut && reach && best < 7) {
      if (tick % 8 == 2 && (reach > 40 ? !air : y < by + 26)) pad = power ? kPadPower : kPadBreak;
      else if (tick % 8 == 0 && *SmwPlayerCtxByte(slot, &player_facing_direction) != (bx > x)) pad = bx < x ? kLeft : kRight;
      to = x;
      jump = reach < 40 && y > by + 14;  // A ledge is too low to reach over the pipe's rim.
    } else if (near && state == kOut && !reach) {
      bool above = y < by - 14;
      if (air) to = above ? bx : to, jump = !above || (int8)*SmwPlayerCtxByte(slot, &player_yspeed) < 0;
      else jump = best < 7;
    }
  }
  if (!camps && !near && !taken) to = PipeAt(2);  // Near to all of them.
  else if (!camps && !near)
    for (int i = 0; i < 2 * kPipes - 1; i++) {  // Pipes, and the ledges between them.
      int at = kPipeX + i * kPipeStep / 2, far = abs(at - x) + (PipesBlock(taken, x, at) ? 200 : 0) + (i & 1 ? 100 : 0);
      if (!(i & 1 ? wet : taken >> i / 2 & 1) && far < best) best = far, to = at;
    }
  if (!air && !jump && !pad && abs(to - x) > 6) {  // Up from a ledge, or over it while the lava is there.
    int edge = abs((x - kPipeX + kPipeStep / 2) % kPipeStep - kPipeStep / 2);
    jump = y > kPipeTop + 4 || (wet && edge > 9);
  }
  int rise = state == kRising ? spr_decrementing_table1540[k] : 0;
  if (near && state == kOut) taken &= ~(1 << home);
  int speed = (int8)*SmwPlayerCtxByte(slot, &player_yspeed);
  if (!speed) speed = 1;
  int safe = WendySafe(x, y, to, air ? speed : jump ? -80 : 0, taken, rise);
  if (!camps && !air && jump && safe < (near && state == kOut ? 26 : 99)) jump = false, to = x, safe = WendySafe(x, y, x, 0, taken, rise);  // Not a good moment.
  for (int i = 0; !camps && i < 10 && safe < (air ? 99 : 18); i++) {  // Late, so that a jump isn't wasted. Something better than the plan?
    static const int8_t kSteer[5] = {0, -20, 20, -44, 44};
    int end = IntMax(24, IntMin(232, x + kSteer[i % 5])), now = WendySafe(x, y, end, air ? speed : i < 5 ? 0 : -80, taken, rise);
    if ((air && i >= 5) || now <= safe) continue;
    safe = now, to = end, pad &= ~(uint32_t)(kLeft | kRight);
    if (!air) dodge = jump = i >= 5;
  }
  if (!air) full = jump && (!(near && state == kOut) || dodge || abs(to - x) > 12);  // A strike needs only a hop.
  if (air && (full || safe < 99)) jump = speed < 0;
  held = jump ? air || held < 4 ? held + 1 : 0 : 0;  // A fresh press that lasts.
  if (held) pad |= kJump;
  if (wet && !(near && OwArenaLava() >= kLavaNear + 24) && air && speed > 0 && y > kPipeTop - 60) to = PipeAt(IntMax(0, IntMin(kPipes - 1, (x - kPipeX + kPipeStep / 2) / kPipeStep))), pad &= ~(uint32_t)(kLeft | kRight);
  if (!pad || !(pad & (kLeft | kRight))) pad |= to < x - 3 ? kLeft : to > x + 3 ? kRight : 0;
  return pad;
}

// Where the car will be in t frames, for the bots: the game's own steps, but nothing new is dropped. x is its middle, y its top.
typedef struct CarSim { int x, y, vx, vy, state, wait, turn_x, turn_y; } CarSim;  // x, y in 1/16 px.

static CarSim CarNow(int k) {
  return (CarSim){((int16)GetSprXPos(k) + 16) * 16, (int16)GetSprYPos(k) * 16, (int8)spr_xspeed[k], (int8)spr_yspeed[k], spr_table151c[k],
                  IntMax(IntMax(bowserbattle_var14b1, bowserbattle_var14b6), bowserbattle_var14b5), spr_table1528[k] & 1, spr_table1534[k] & 1};
}

static void CarStep(CarSim *c, int player_x) {
  if (c->wait) {
    c->wait--;
    return;
  }
  c->x += c->vx, c->y += c->vy;
  int right = player_x * 16 > c->x;
  if (c->state == kCarFights) {
    c->vx += c->turn_x ? 1 : -1, c->vy += c->turn_y ? -1 : 1;
    if (abs(c->vx) == 56) c->turn_x ^= 1;
    if (abs(c->vy) == 28) c->turn_y ^= 1;
  } else if (c->state == kCarFights + 1) {
    c->vx = IntMax(-32, IntMin(32, c->vx + (right ? 1 : -1)));
    c->vy = IntMax(-32, IntMin(32, c->vy + (c->y < 256 ? 2 : -2)));
  } else {
    c->vy += 3;
    if (c->y >= 1600) c->y = 1600, c->vy = -96, c->vx = right ? 16 : -16;
  }
}

// Does something thrown up from x after `wait` frames come down on his head? The body underneath swallows it.
static bool ThrowHits(CarSim c, int x, int y, int vx, int wait) {
  for (int i = 0; i < wait; i++) CarStep(&c, x);
  if (c.wait > 3) return false;
  int ix = x * 16, iy = y * 16, vy = -112;
  for (int i = 0; i < 110 && iy < y * 16 + 16; i++) {
    CarStep(&c, x);
    ix += vx, iy += vy, vy = IntMin(64, vy + 3);
    int dx = abs(ix - c.x) >> 4, top = (iy - c.y) >> 4;
    if (dx < 36 && top + 13 > 32 && top < 88) return false;
    if (dx < 34 && top + 13 > 6 && top < 22) return true;
  }
  return false;
}

// Frames until something hits a player who walks to a place, or jumps (speed -80) on the way. 99: nothing soon.
static int RoofSafe(int k, int x, int y, int to, int vx, int speed, int tall) {
  CarSim c = CarNow(k);
  bool fights = c.state >= kCarFights && !bowserbattle_var14b5;
  for (int t = 0, py = y * 8, at = x * 32; t <= (speed ? 80 : 36); t++) {
    int px = at / 32, feet, want = to < px - 3 ? -40 : to > px + 3 ? 40 : 0;  // Speeds here are in 1/32 px.
    int gain = want * vx < 0 ? 8 : 3;
    vx += IntMax(-gain, IntMin(gain, want - vx)), at += vx;
    if (speed) py = IntMin(192 * 8, py + speed / 2), speed += speed < 0 ? 3 : 6;
    feet = py / 8;
    CarStep(&c, px);
    int cx = c.x >> 4, cy = c.y >> 4;
    if (fights && feet > cy && feet - tall < cy + (abs(cx - px) < 24 ? 98 : abs(cx - px) < 36 ? 88 : 0)) return t;
    for (int i = 0; i < 12; i++) {
      int id = spr_spriteid[i], ex = (int16)GetSprXPos(i) + 8, ey = (int16)GetSprYPos(i) + 16, vx = (int8)spr_xspeed[i], vy = (int8)spr_yspeed[i];
      if (spr_current_status[i] != 8 || (id != kMechakoopa && id != kBall && id != kLavaBubble)) continue;
      int half = id == kBall ? 24 : id == kLavaBubble ? 15 : 16, high = id == kBall ? 42 : 16;
      ex += vx * t / 16, ey = IntMin(192, ey + (vy * t + (id == kBall ? t * t * 3 / 2 : 0)) / 16);
      if (id == kBall && !vx && ey > 150 && abs(ex - px) < 60) half = 40;
      if (abs(ex - px) < half && feet > ey - high && feet - tall < ey) return t;
    }
  }
  return 99;
}

// Stuns a Mechakoopa, fetches it, and throws it from where it will come down on him.
static uint32_t RoofPad(int slot, int x, int y, bool air, unsigned tick, bool blade, bool strikes_car, bool keeps) {
  enum { kRight = 0x80, kLeft = 0x40, kUp = 0x10, kJump = 1 };
  static int held, still;
  int k = Car(), to = 100 + (int)(g_ow.seed % 5) * 14, speed = (int8)*SmwPlayerCtxByte(slot, &player_yspeed), xspeed = (int8)*SmwPlayerCtxByte(slot, &player_xspeed);
  uint32_t pad = 0;
  bool jump = false, carries = g_ow.acts[slot].carry;
  int tall = *SmwPlayerCtxByte(slot, &player_current_power_up) ? 26 : 14;
  if (k < 0) return 0;
  CarSim car = CarNow(k);
  int cx = car.x >> 4, near = -1, best = 999;
  for (int j = 0; j < 2; j++) {
    int d = abs((int16)GetSprXPos(j) + 8 - x) - (spr_current_status[j] == 9 ? 60 : 0);
    if (spr_spriteid[j] == kMechakoopa && (spr_current_status[j] == 8 || spr_current_status[j] == 9) && d < best) best = d, near = j;
  }
  bool ball = spr_current_status[8] == 8 && spr_spriteid[8] == kBall, fights = car.state >= kCarFights;
  if (strikes_car) {
    to = cx;
    jump = air || abs(to - x) < 50;
    if (tick % 8 == 2) pad = kPadBreak;
  } else if (carries && keeps) {
    return 0;
  } else if (carries && (!fights || spr_decrementing_table1540[(g_ow.acts[slot].carry & kOwCarrySlot) - 1] < 20)) {
    return tick & 1 ? kPadBreak : 0;  // It wakes in his hands.
  } else if (carries) {
    best = 999;
    for (int at = 24; at <= 232; at += 4) {
      int wait = abs(at - x) * 4 / 5 + 4;
      if (wait < best && ThrowHits(car, at < x ? at - 10 : at + 10, y - 19, 0, wait)) best = wait, to = at;
    }
    if (best == 999) to = cx < 128 ? 200 : 56;
    if (!air && ThrowHits(car, x + (*SmwPlayerCtxByte(slot, &player_facing_direction) ? 10 : -10), y - 19, xspeed / 2, 1)) {
      still = 80;  // He follows the player: stay where the throw was planned for.
      return kUp | (tick & 1 ? kPadBreak : 0);
    }
  } else if (near >= 0) {
    int mx = (int16)GetSprXPos(near) + 8, my = (int16)GetSprYPos(near) + 16, side = x < mx ? -1 : 1;
    if (mx < 40) side = 1;
    if (mx > 216) side = -1;
    if (spr_current_status[near] == 9 && fights && spr_decrementing_table1540[near] > 60) {
      to = mx;
      if (abs(mx - x) < 18 && !air && my > y - 10) pad = tick & 1 ? kPadPlace : 0;
    } else if (blade) {
      to = mx + side * 30;
      if (abs(to - x) < 12 && abs(my - y) < 24) pad = tick % 8 == 2 ? kPadBreak : side > 0 ? kLeft : kRight, to = x;
    } else {
      to = air && y < my - 12 ? mx : mx + side * 34;
      jump = air ? speed < 0 : abs(to - x) < 10;
    }
  } else if (fights) {
    to = cx < 128 ? 200 : 56;  // Out from under him.
  }
  if (still && still--) to = x, jump = false, pad = 0;
  to = IntMax(16, IntMin(240, to));
  int safe = RoofSafe(k, x, y, to, xspeed * 2, air ? speed ? speed : 1 : jump ? -80 : 0, tall);
  for (int i = 0; !strikes_car && i < 14 && safe < (air ? 99 : 30); i++) {  // A clean jump over the ball first: backing off ends in a corner.
    bool leap = !air && ball == (i < 7);
    static const int16_t kSteer[7] = {0, -24, 24, -60, 60, -110, 110};
    int end = IntMax(16, IntMin(240, x + kSteer[i % 7])), now = RoofSafe(k, x, y, end, xspeed * 2, air ? speed ? speed : 1 : leap ? -80 : 0, tall);
    if ((air ? i >= 7 : leap && now < 99) || now <= safe) continue;
    safe = now, to = end, pad &= ~(uint32_t)(kLeft | kRight);
    if (!air) jump = leap;
  }
  if (jump && !air && held > 3) jump = false;
  if (air && speed < 0) jump = true;  // Full height.
  held = jump ? held + 1 : 0;
  if (!(pad & (kLeft | kRight))) pad |= to < x - 3 ? kLeft : to > x + 3 ? kRight : 0;
  return pad | (jump ? kJump : 0);
}

static bool Hungry(int slot, int player) {
  const OwMeal *meal = &g_ow.farm.meals[player];
  return g_ow.hp[slot].hp <= OwHpMax(&g_ow.hp[slot]) / 2 && OwFoodHeal(g_ow.inv[slot].item[1]) && !meal->eating && !meal->wait;
}

bool OwArenaScript(int script, unsigned tick, uint32_t *pad) {
  enum { kRight = 0x80, kLeft = 0x40, kRun = 2, kJump = 1 };
  static int fights, was = -1;
  static unsigned in_room;
  static bool held, won;  // Larry and Bowser give no key.
  *pad = 0;
  bool idle = script == 140 || script == 164;  // Stands still in every fight.
  if (idle) script = 71;
  bool strikes_car = script == 165, keeps = script == 166;
  if (script >= 160) script = script > 163 ? 70 : script - 90;
  bool camps = script == 105, mixed = script == 106;  // Stays on its pipe; stomps, throws and strikes.
  if (camps || mixed) script = 70;
  script -= script == 104 ? 0 : script >= 100 ? 30 : script >= 80 ? 10 : script >= 76 ? 6 : 0;
  const OwArena *room = OwBossTestArena();
  if (!g_ow.booted || misc_game_mode != 20 || (!room->height && !g_ow.arena) || g_ow.clock < 200) return true;
  int player = OwZoneLocalPlayer(), slot = 0;
  for (int s = 0; s < OwZoneSlots(); s++)
    if (OwZonePlayer(s) == player) slot = s;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8, y = (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32;
  bool air = *SmwPlayerCtxByte(slot, &player_in_air_flag), blade = OwItem(OwInvSelectedItem(&g_ow.inv[slot]))->tool.kind == kToolMelee;
  if (script == 104) script = 70, blade = false;
  bool power = g_ow.inv[slot].equip >= kOwItemCape;  // A cape or a flower (SMW_OW_EQUIP=17, 18).
  int to = x;
  bool jump = false;
  if (g_ow.arena != was && (was = g_ow.arena)) fights++;
  if (script >= 74 && !g_ow.arena) return true;
  if (!g_ow.arena) {
    in_room = 0;
    if (script != 72 && (g_ow.story.beaten || won || (script == 73 && fights))) return true;  // Stay.
    int gate = (room->gate_in - g_ow.window_x0) * 16;
    to = gate - 24;
    if (script == 72 && !g_ow.story.beaten) to -= tick % 200 < 100 ? 170 : 210, jump = tick % 50 < 25;  // Then wait there for the others.
    const OwCap *cap = &g_ow.caps[player];
    if (script == 72 && OwInvSelectedItem(&g_ow.inv[slot]) == kOwItemBounceCap) {
      if (cap->until > g_ow.clock) to = (cap->x - g_ow.window_x0) * 16 + 8, jump = true;
      else to = x, *pad = tick % 60 ? 0 : kPadPlace;
    }
    if (script != 72 && !g_ow.bosses[0].kind && abs(x - to) < 10 && tick % 30 == 0) *pad = kPadPlace;
  } else {
    if ((Larry() || Bowser()) && Fight()->state == kBossBeaten) won = true;
    if (script == 73 && ++in_room > 600) {
      *pad = kPadInv;
      return true;
    }
    if (script == 71 && (fights == 1 || idle)) return true;
    if (Bowser()) {
      *pad = RoofPad(slot, x, y, air, tick, blade, strikes_car, keeps);
      bool loose = spr_current_status[0] == 9 || spr_current_status[1] == 9;  // Place would pick it up.
      if (Hungry(slot, player) && !g_ow.acts[slot].carry && !strikes_car && !loose) *pad = (*pad & ~(kPadBreak | kPadPlace)) | (g_ow.inv[slot].selected == 1 ? tick & 1 ? kPadPlace : 0 : 2 * kPadSlot);
      else if (g_ow.inv[slot].selected) *pad = (*pad & ~kPadBreak) | kPadSlot;
      return true;
    }
    if (Hall()) {
      int item = OwInvSelectedItem(&g_ow.inv[slot]);
      *pad = HallPad(x, y, air, tick, item == kOwItemHammer || item == kOwItemBoomerang ? 62 : blade || power ? 28 : 0, power);
      if (Fight()->kind == kOwBossRoy || Fight()->kind == kOwBossLudwig) {
        if (Hungry(slot, player)) *pad |= g_ow.inv[slot].selected == 1 ? tick & 1 ? kPadPlace : 0 : 2 * kPadSlot;
        else if (g_ow.inv[slot].selected == 1) *pad = (*pad & ~kPadBreak) | kPadSlot;
      }
      return true;
    }
    if (Wendy()) {
      int style = mixed ? Fight()->attacks & 3 : 2, hand = style == 1 ? 2 : 0;
      int item = g_ow.inv[slot].item[hand];
      blade = OwItem(item)->tool.kind == kToolMelee && (blade || mixed);
      *pad = WendyPad(slot, x, y, air, tick, item == kOwItemHammer || item == kOwItemBoomerang ? 62 : style && (blade || power) ? 28 : 0, power, camps);
      if (!camps && Hungry(slot, player)) *pad |= g_ow.inv[slot].selected == 1 ? tick & 1 ? kPadPlace : 0 : 2 * kPadSlot;
      else if (g_ow.inv[slot].selected != hand) *pad = (*pad & ~kPadBreak) | (hand + 1) * kPadSlot;
      return true;
    }
    if (OwArenaTilts()) {
      if (Larry() && Fight()->state == kBossWalk && Fight()->timer < g_ow.seed % 5 * 30) return true;  // Nothing else differs between worlds.
      *pad = IggyPad(slot, x, y, air, tick, blade, power);
      if (Larry() && Hungry(slot, player)) *pad = (*pad & ~kPadBreak) | (g_ow.inv[slot].selected == 1 ? tick & 1 ? kPadPlace : 0 : 2 * kPadSlot);
      else if (Larry() && g_ow.inv[slot].selected) *pad = (*pad & ~kPadBreak) | kPadSlot;
      return true;
    }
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
