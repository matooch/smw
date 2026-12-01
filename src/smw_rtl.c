#include "smw_rtl.h"
#include "variables.h"
#include <time.h>
#include "common_cpu_infra.h"
#include "consts.h"
#include "snes/snes.h"
#include "src/funcs.h"
#include "assets/smw_assets.h"

const uint8 *ptr_layer1_data;
const uint8 *ptr_layer2_data;
uint8 ptr_layer2_is_bg;

uint8 *ptr_lo_map16_data;
uint8 *ptr_lo_map16_data_bak;

bool g_lunar_magic;
bool g_simultaneous_coop;
int g_simultaneous_players = 2;

const uint8 *GetSlopeSteepness(void);


void AddSprXPos(uint8 k, uint16 x) {
  AddHiLo(&spr_xpos_hi[k], &spr_xpos_lo[k], x);
}

void AddSprYPos(uint8 k, uint16 y) {
  AddHiLo(&spr_ypos_hi[k], &spr_ypos_lo[k], y);
}

void AddSprXYPos(uint8 k, uint16 x, uint16 y) {
  AddHiLo(&spr_xpos_hi[k], &spr_xpos_lo[k], x);
  AddHiLo(&spr_ypos_hi[k], &spr_ypos_lo[k], y);
}

uint16 GetSprXPos(uint8 k) {
  return PAIR16(spr_xpos_hi[k], spr_xpos_lo[k]);
}

uint16 GetSprYPos(uint8 k) {
  return PAIR16(spr_ypos_hi[k], spr_ypos_lo[k]);
}

void SetSprXPos(uint8 k, uint16 x) {
  spr_xpos_hi[k] = x >> 8;
  spr_xpos_lo[k] = x;
}

void SetSprYPos(uint8 k, uint16 y) {
  spr_ypos_hi[k] = y >> 8;
  spr_ypos_lo[k] = y;
}

void SetSprXYPos(uint8 k, uint16 x, uint16 y) {
  SetHiLo(&spr_xpos_hi[k], &spr_xpos_lo[k], x);
  SetHiLo(&spr_ypos_hi[k], &spr_ypos_lo[k], y);
}

void SmwSavePlaythroughSnapshot() {
  char buf[128];
  snprintf(buf, sizeof(buf), "playthrough/%d_%d_%d.sav", ow_level_number_lo, misc_exit_level_action, (int)time(NULL));
  RtlSaveSnapshot(buf, false);
}

void UploadOAMBuffer() {  // 008449
  memcpy(g_ppu->oam, g_ram + 0x200, 0x220);
  RtlPpuWrite(OAMADDH, 0x80);
  RtlPpuWrite(OAMADDL, mirror_oamaddress_lo);
}


bool SmwUsesWideSpriteRange(void) {
  return RtlUsesOnlyNativeFrames() && !g_debug_flag && !g_lunar_magic &&
         misc_game_mode == 0x14 && !(misc_level_layout_flags & 1) &&
         (mirror_bgmode_and_tile_size_setting & 7) == 1;
}

bool SmwLevelSpriteInWideRange(uint8 sprite_id, int spawn_x) {
  if (sprite_id == kSmwChainedPlatform) {
    return spawn_x + kSmwChainedPlatformRightReach > -kSmwWideSpriteMargin &&
           spawn_x - kSmwChainedPlatformLeftReach < kPpuXPixels + kSmwWideSpriteMargin;
  }
  return spawn_x >= -kSmwWideSpriteMargin && spawn_x < kPpuXPixels + kSmwWideSpriteMargin;
}

bool SmwSpriteInWideRange(uint8 sprite_slot) {
  uint8 sprite_id = spr_spriteid[sprite_slot];
  int x = (int16)(GetSprXPos(sprite_slot) - mirror_current_layer1_xpos);
  if (sprite_id == kSmwChainedPlatform)
    x -= kSmwChainedPlatformInitXOffset;
  return SmwLevelSpriteInWideRange(sprite_id, x) && SmwUsesWideSpriteRange();
}

static uint16 SmwReadForegroundBlock(const uint16 *layout, int x, int y) {
  int offset = layout[x >> 8] + (y & ~15) + ((x >> 4) & 15);
  return g_ram[offset] | g_ram[offset + 0x10000] << 8;
}

enum {
  kLocalActorScale = 16,
  kLocalSpeedScale = 256,
  kLocalActorMaxGap = 224,
  kLocalCoopZoomRows = 16,
  kLocalCoopBaseRows = 224,
};

typedef struct LocalCoopActor {
  int x, feet, vx, vy;
  bool active, grounded, facing_left, bubbled, mounted;
  uint8 power, run_meter, takeoff, invulnerable, rescue_delay;
  uint8 walk_frame, walk_timer, star_timer;
  uint8 yoshi_walk_frame, yoshi_walk_timer, yoshi_turn_timer, tongue_timer;
  uint8 tongue_slot, tongue_status, swallow_timer;
  uint8 held_shell, recent_shell, shell_grace;
} LocalCoopActor;

static LocalCoopActor g_local_luigi, g_local_mario_bubble;
static uint8 g_rescue_bubble_gfx[128 * 24];
static uint32 g_local_coop_extra_rows[2 * kLocalCoopZoomRows][kPpuBufferWidth];

typedef struct LocalRewardCopy {
  uint16 x, y;
  uint8 id;
  bool second_player;
} LocalRewardCopy;

static LocalRewardCopy g_local_reward_copies[16];
static unsigned g_local_reward_count;
// The native engine can drive one Yoshi. This slot uses the second-rider logic,
// and swaps when the players choose different mounts.
static uint8 g_extra_yoshi_slot;  // Sprite slot plus one, or zero when absent.

static bool SmwLocalCoopRoom(void) {
  // Start with the stock Yoshi's Island 2 main room.
  return g_simultaneous_coop && misc_game_mode == 0x14 && ow_level_number_lo == 0x2a &&
         !counter_sublevels_entered && !misc_level_mode_setting;
}

bool SmwLocalCoopBlockAlreadyHit(void) {
  if (!SmwLocalCoopRoom() || misc_current_layer_being_processed)
    return false;
  for (int k = 0; k < 4; ++k)
    if (bounce_spr_spriteid[k] && !bounce_spr_current_status[k] &&
        PAIR16(bounce_spr_xpos_hi[k], bounce_spr_xpos_lo[k]) == (blocks_xpos & ~15) &&
        PAIR16(bounce_spr_ypos_hi[k], bounce_spr_ypos_lo[k]) == (blocks_ypos & ~15))
      return true;
  return false;
}

static bool SmwHasExtraLocalYoshi(void) {
  if (!g_extra_yoshi_slot)
    return false;
  int k = g_extra_yoshi_slot - 1;
  return spr_current_status[k] >= 8 && (spr_spriteid[k] == 0x2c || spr_spriteid[k] == 0x35);
}

static void SmwSpawnLocalRewardCopies(void) {
  unsigned spawned = 0;
  while (spawned < g_local_reward_count) {
    int k = 11;
    while (k >= 0 && spr_current_status[k])
      --k;
    if (k < 0)
      break;
    LocalRewardCopy reward = g_local_reward_copies[spawned++];
    bool egg = reward.id == 0x2c;
    spr_current_status[k] = egg ? 9 : 8;
    spr_spriteid[k] = reward.id;
    SetSprXYPos(k, reward.x, reward.y);
    InitializeNormalSpriteRAMTables(k);
    spr_load_status_table_index[k] = 0xff;
    spr_yspeed[k] = -48;
    spr_decrementing_table154c[k] = 44;
    spr_decrementing_table1540[k] = egg ? 0 : 62;
    if (egg) {
      spr_table151c[k] = 0x35;
      if (reward.second_player)
        g_extra_yoshi_slot = k + 1;
    } else if (reward.second_player) {
      spr_table157c[k] = 1;
    }
  }
  g_local_reward_count -= spawned;
  memmove(g_local_reward_copies, g_local_reward_copies + spawned,
          g_local_reward_count * sizeof(*g_local_reward_copies));
}

static bool SmwHasLocalYoshiReward(bool extra) {
  for (int k = 0; k < 12; ++k)
    if ((g_extra_yoshi_slot == k + 1) == extra && spr_current_status[k] >= 8 &&
        (spr_spriteid[k] == 0x35 || (spr_spriteid[k] == 0x2c && spr_table151c[k] == 0x35)))
      return true;
  for (unsigned i = 0; i < g_local_reward_count; ++i)
    if (g_local_reward_copies[i].id == 0x2c && g_local_reward_copies[i].second_player == extra)
      return true;
  return false;
}

bool SmwQueueLocalBlockRewards(uint8 reward) {
  if (!SmwLocalCoopRoom() || (reward > 5 && reward != 12))
    return false;
  SmwSpawnLocalRewardCopies();
  if (g_local_reward_count + 2 > countof(g_local_reward_copies))
    return false;
  const bool yoshi = reward == 12;
  int x = blocks_xpos, y = blocks_ypos;
  if ((uint8)misc_current_layer_being_processed) {
    x -= misc_second_level_layer_xpos;
    y -= misc_second_level_layer_ypos;
  }
  for (unsigned player = 0; player < 2; ++player) {
    uint8 id = 0x73 + reward;
    if (yoshi)
      id = SmwHasLocalYoshiReward(player != 0) ? 0x78 : 0x2c;
    int reward_x = player ? x + (x >= 16 ? -16 : 16) : x;
    g_local_reward_copies[g_local_reward_count++] =
        (LocalRewardCopy){.x = reward_x, .y = y, .id = id, .second_player = player != 0};
  }
  io_sound_ch3 = yoshi ? 3 : 2;
  SmwSpawnLocalRewardCopies();
  return true;
}

bool SmwLuigiCarriesShell(uint8 slot) {
  return SmwLocalCoopRoom() && g_local_luigi.held_shell == slot + 1;
}

static void SmwDropLuigiShell(LocalCoopActor *actor) {
  if (!actor->held_shell)
    return;
  int k = actor->held_shell - 1;
  actor->held_shell = 0;
  if (spr_current_status[k] == 11) {
    spr_current_status[k] = 9;
    spr_xspeed[k] = spr_yspeed[k] = 0;
    spr_decrementing_table154c[k] = 16;
  }
}

static bool SmwLocalCoopSolid(int x, int y) {
  if (x < 0 || x >= misc_screens_in_lvl * 256)
    return true;
  if (y < 0 || y >= 0x1b0)
    return false;
  uint16 block = SmwReadForegroundBlock(GetLayerLayoutPtr(0, 0), x, y);
  if (block >= 0x16e && block < 0x1d8) {
    unsigned shape = GetSlopeSteepness()[block - 0x16e];
    return (y & 15) >= (int8)kSlopeDataTables_ShapeOfSlope[shape * 16 + (x & 15)];
  }
  return block >= 0x100 && block < 0x16e && !(block >= 0x121 && block <= 0x124);
}

static bool SmwLocalActorBlocked(int x, int feet, int height) {
  return SmwLocalCoopSolid(x + 3, feet - height) ||
         SmwLocalCoopSolid(x + 12, feet - height) ||
         SmwLocalCoopSolid(x + 3, feet - 1) ||
         SmwLocalCoopSolid(x + 12, feet - 1);
}

static int SmwLocalActorHeight(const LocalCoopActor *actor) {
  return (actor->power ? 26 : 16) + (actor->mounted ? 14 : 0);
}

static bool SmwPlaceLocalLuigi(void) {
  int x = IntMax(0, IntMin(player_xpos + 20, misc_screens_in_lvl * 256 - 16));
  int feet = (int16)player_ypos + 32;
  LocalCoopActor *actor = &g_local_luigi;
  int height = SmwLocalActorHeight(actor);
  // Regroup only on a clear patch of ground adjacent to the primary player.
  if (SmwLocalActorBlocked(x, feet, height) || !SmwLocalActorBlocked(x, feet + 1, height)) {
    x = player_xpos;
    if (SmwLocalActorBlocked(x, feet, height) || !SmwLocalActorBlocked(x, feet + 1, height))
      return false;
  }
  SmwDropLuigiShell(actor);
  *actor = (LocalCoopActor){.x = x * kLocalActorScale, .feet = feet * kLocalActorScale,
                            .grounded = true, .active = true, .power = actor->power,
                            .mounted = actor->mounted, .star_timer = actor->star_timer};
  return true;
}

static uint16 SmwLocalBlockAt(int x, int y) {
  if (x < 0 || x >= misc_screens_in_lvl * 256 || y < 0 || y >= 0x1b0)
    return 0;
  return SmwReadForegroundBlock(GetLayerLayoutPtr(0, 0), x, y);
}

static bool SmwLocalLuigiHitCeiling(const LocalCoopActor *actor, int x, int head) {
  // Only test tiles the head is entering this tick, with center priority at seams.
  if ((head & 15) != 15)
    return false;
  const int offsets[] = {8, 3, 12};
  for (int i = 0; i < countof(offsets); ++i) {
    int hit_x = x + offsets[i];
    uint16 block = SmwLocalBlockAt(hit_x, head);
    if (block < 0x111 || block >= 0x12e)
      continue;
    blocks_xpos = hit_x;
    blocks_ypos = head;
    misc_current_layer_being_processed = 0;
    uint8 mario_speed = player_yspeed;
    SmwLuigiHitBlock((uint8)block, actor->power, actor->star_timer != 0);
    player_yspeed = mario_speed;
    return true;
  }
  return false;
}

static void SmwLocalLuigiCollectCoins(const LocalCoopActor *actor) {
  int x = actor->x >> 4;
  int feet = actor->feet >> 4;
  for (int ty = (feet - SmwLocalActorHeight(actor)) & ~15; ty < feet; ty += 16) {
    for (int tx = (x + 3) & ~15; tx <= x + 12; tx += 16) {
      uint16 block = SmwLocalBlockAt(tx, ty);
      if (block >= 0x2a && block <= 0x2c) {
        blocks_xpos = tx;
        blocks_ypos = ty;
        misc_current_layer_being_processed = 0;
        RunPlayerBlockCode_00F309(block);
      }
    }
  }
}

static bool SmwLocalCoopBothPlaying(void) {
  return SmwLocalCoopRoom() && g_local_luigi.active && !g_local_luigi.bubbled &&
         !g_local_mario_bubble.bubbled && player_current_state != 9 && !timer_end_level;
}

static int SmwLocalLimitPlayerX(int previous, int proposed, int partner, int unit) {
  int limit = kLocalActorMaxGap * unit;
  // Being displaced outside the limit must leave the return path open.
  return IntMax(IntMin(previous, partner - limit), IntMin(proposed, IntMax(previous, partner + limit)));
}

void SmwLimitLocalMarioX(uint16 old_x) {
  if (!SmwLocalCoopBothPlaying())
    return;
  int proposed = (int16)player_xpos;
  int x = SmwLocalLimitPlayerX((int16)old_x, proposed, g_local_luigi.x >> 4, 1);
  if (x != proposed) {
    player_xpos = x;
    player_sub_xpos = player_sub_xspeed = player_xspeed = 0;
  }
}

static void SmwSweepLocalActor(LocalCoopActor *actor, bool vertical) {
  int *position = vertical ? &actor->feet : &actor->x;
  int *speed = vertical ? &actor->vy : &actor->vx;
  int target = *position + (vertical ? *speed : *speed / kLocalSpeedScale);
  bool tethered = false;
  if (!vertical && SmwLocalCoopBothPlaying()) {
    int limited = SmwLocalLimitPlayerX(*position, target, (int16)player_xpos * kLocalActorScale, kLocalActorScale);
    tethered = target != limited;
    target = limited;
  }
  int step = *speed < 0 ? -1 : 1;
  int px = *position >> 4;
  int goal = target >> 4;
  int fixed_axis = (vertical ? actor->x : actor->feet) >> 4;
  while (px != goal) {
    int next = px + step;
    int x = vertical ? fixed_axis : next;
    int feet = vertical ? next : fixed_axis;
    int height = SmwLocalActorHeight(actor);
    bool hit = vertical && step < 0 && SmwLocalLuigiHitCeiling(actor, x, feet - height);
    if (hit || SmwLocalActorBlocked(x, feet, height)) {
      if (!vertical && actor->grounded && !SmwLocalActorBlocked(x, feet - 2, height)) {
        fixed_axis -= 2;
        actor->feet = fixed_axis * kLocalActorScale;
      } else {
        *position = px * kLocalActorScale;
        *speed = 0;
        return;
      }
    }
    px = next;
  }
  *position = target;
  if (tethered)
    *speed = 0;
}

static void SmwReleaseLuigiTongueCatch(LocalCoopActor *actor, bool spit);

static void SmwBubbleLocalLuigi(LocalCoopActor *actor) {
  SmwDropLuigiShell(actor);
  SmwReleaseLuigiTongueCatch(actor, false);
  actor->mounted = false;
  actor->star_timer = 0;
  actor->bubbled = true;
  actor->power = actor->run_meter = actor->takeoff = 0;
  actor->vx = actor->vy = 0;
  actor->rescue_delay = 20;
  // Bring Luigi back into view after a pit fall or a hit near the edge.
  int mario_feet = (int16)player_ypos + 32;
  actor->feet = IntMin(actor->feet, (mario_feet + 16) * kLocalActorScale);
  io_sound_ch1 = 0x0f;
}

static int SmwApproach(int value, int target, int speed) {
  return value + IntMax(-speed, IntMin(target - value, speed));
}

static bool SmwMoveRescueBubble(LocalCoopActor *actor, int toward_x, int toward_feet, int side) {
  int target_x = IntMax(0, IntMin(toward_x + side * 24, misc_screens_in_lvl * 256 - 16));
  actor->x = SmwApproach(actor->x, target_x * kLocalActorScale, 12);
  actor->feet = SmwApproach(actor->feet, (toward_feet - 18) * kLocalActorScale, 14);
  if (actor->rescue_delay) {
    --actor->rescue_delay;
    return false;
  }
  return true;
}

static bool SmwRescueBubbleContact(const LocalCoopActor *actor, CollInfo *clip) {
  SetHiLo(&clip->r10, &clip->r4, (actor->x >> 4) - 6);
  SetHiLo(&clip->r11, &clip->r5, (actor->feet >> 4) - 32);
  clip->r6 = clip->r7 = 28;
  return StandardSpriteToSpriteCollisionChecks_CheckContact(clip);
}

bool SmwLocalMarioBubbled(void) {
  return g_local_mario_bubble.bubbled && SmwLocalCoopRoom();
}

static void SmwParkBubbledMario(void) {
  // Keep the native player out of sprite hitboxes while Luigi plays the room.
  player_xpos = player_current_xpos = g_local_luigi.x >> 4;
  player_ypos = player_current_ypos = -512;
  player_on_screen_pos_y = 0x200;
  player_relative_position_needed_to_scroll_screen = 128;
}

static void SmwSetMarioRescuePosition(int x, int feet) {
  player_xpos = player_current_xpos = x;
  player_ypos = player_current_ypos = feet - 32;
  player_sub_xpos = player_sub_ypos = player_sub_xspeed = 0;
  player_xspeed = 0;
}

bool SmwTryBubbleLocalMario(void) {
  if (!SmwLocalCoopRoom() || player_current_state == 9 || timer_end_level)
    return false;
  if (!(counter_timer_hundreds | counter_timer_tens | counter_timer_ones) || g_local_luigi.bubbled) {
    if (g_local_mario_bubble.bubbled) {
      SmwSetMarioRescuePosition(g_local_luigi.x >> 4, g_local_luigi.feet >> 4);
      g_local_mario_bubble.bubbled = false;
    }
    return false;
  }
  if (!g_local_luigi.active)
    return false;
  if (g_local_mario_bubble.bubbled)
    return true;

  int x = IntMax(0, IntMin((int16)player_xpos, misc_screens_in_lvl * 256 - 16));
  int luigi_feet = g_local_luigi.feet >> 4;
  int feet = IntMin((int16)player_ypos + 32, luigi_feet + 16);
  g_local_mario_bubble = (LocalCoopActor){
      .x = x * kLocalActorScale, .feet = feet * kLocalActorScale,
      .bubbled = true, .facing_left = !player_facing_direction, .rescue_delay = 20};
  if (player_riding_yoshi_flag && sprites_yoshi_slot_index) {
    uint8 slot = sprites_yoshi_slot_index - 1;
    spr_table00c2[slot] = 0;
    spr_xspeed[slot] = 0;
  }
  if (player_carrying_something_flag1 | player_carrying_something_flag2) {
    for (int k = 0; k < 12; ++k)
      if (spr_current_status[k] == 11 && !SmwLuigiCarriesShell(k))
        spr_current_status[k] = 9;
    player_carrying_something_flag1 = player_carrying_something_flag2 = 0;
  }
  player_riding_yoshi_flag = player_relative_yposition_during_screen_shake = 0;
  yoshi_carry_over_levels_flag = 0;
  player_current_power_up = player_spin_jump_flag = player_cape_flying_phase = 0;
  player_climbing_flag = player_ducking_flag = player_sliding_on_ground = 0;
  timer_inflate_from_pballoon = timer_player_has_pballoon = 0;
  player_xspeed = player_yspeed = 0;
  SmwParkBubbledMario();
  io_sound_ch1 = 0x0f;
  return true;
}

static void SmwStepMarioRescueBubble(const LocalCoopActor *luigi) {
  LocalCoopActor *bubble = &g_local_mario_bubble;
  int x = luigi->x >> 4;
  int feet = luigi->feet >> 4;
  if (!SmwMoveRescueBubble(bubble, x, feet, luigi->facing_left ? -1 : 1) || luigi->grounded ||
      SmwLocalActorBlocked(x, feet, 16))
    return;
  CollInfo clip = {0};
  SetHiLo(&clip.r8, &clip.r0, x + 2);
  SetHiLo(&clip.r9, &clip.r1, feet - (luigi->power ? 26 : 12));
  clip.r2 = 12;
  clip.r3 = luigi->power ? 26 : 12;
  if (!SmwRescueBubbleContact(bubble, &clip))
    return;
  bubble->bubbled = false;
  SmwSetMarioRescuePosition(x, feet);
  player_yspeed = -48;
  player_in_air_flag = 11;
  player_current_pose = 11;
  player_facing_direction = !luigi->facing_left;
  timer_player_hurt = 72;
  io_sound_ch1 = 0x19;
}

static void SmwStepRescueBubble(LocalCoopActor *actor) {
  int mario_feet = (int16)player_ypos + 32;
  if (!SmwMoveRescueBubble(actor, (int16)player_xpos, mario_feet, player_facing_direction ? 1 : -1))
    return;
  CollInfo clip = {0};
  StandardSpriteToSpriteCollisionChecks_GetMarioClipping(&clip);
  if (player_in_air_flag && SmwRescueBubbleContact(actor, &clip) &&
      !SmwLocalActorBlocked(player_xpos, mario_feet, SmwLocalActorHeight(actor))) {
    actor->bubbled = false;
    actor->x = player_xpos * kLocalActorScale;
    actor->feet = mario_feet * kLocalActorScale;
    actor->vy = -48;
    actor->grounded = false;
    actor->invulnerable = 72;
    io_sound_ch1 = 0x19;
  }
}

static void SmwLuigiKickShell(LocalCoopActor *actor, uint8 k, bool left, int extra_speed) {
  SpawnContactEffectFromSide(k);
  spr_table1626[k] = 0;
  spr_table00c2[k] = spr_decrementing_table1540[k];
  spr_current_status[k] = 10;
  spr_xspeed[k] = (left ? -1 : 1) * (46 + extra_speed);
  spr_yspeed[k] = 0;
  spr_decrementing_table154c[k] = 16;
  actor->recent_shell = k + 1;
  actor->shell_grace = 16;
}

static void SmwPositionLuigiShell(const LocalCoopActor *actor, uint8 k) {
  SetSprXPos(k, (actor->x >> 4) + (actor->facing_left ? -11 : 11));
  SetSprYPos(k, (actor->feet >> 4) - (actor->power ? 19 : 17));
  spr_xspeed[k] = spr_yspeed[k] = 0;
}

static void SmwUpdateLuigiShell(LocalCoopActor *actor, bool run) {
  if (!actor->held_shell)
    return;
  uint8 k = actor->held_shell - 1;
  if (spr_current_status[k] != 11) {
    actor->held_shell = 0;
    return;
  }
  SmwPositionLuigiShell(actor, k);
  if (!run) {
    actor->held_shell = 0;
    int speed = (actor->facing_left ? -actor->vx : actor->vx) / kLocalSpeedScale;
    SmwLuigiKickShell(actor, k, actor->facing_left, IntMax(0, speed) / 2);
  }
}

static void SmwLuigiStompBounce(LocalCoopActor *actor, uint8 k, int top) {
  actor->feet = top * kLocalActorScale;
  actor->grounded = false;
  actor->vy = io_controller_hold1_copyp2 & 0x80 ? -88 : -48;
  io_sound_ch1 = 2;
  GivePoints(k, 1);
  SpawnContactEffectFromAbove(k);
}

static bool SmwLocalYoshiAdult(uint8 k) {
  return spr_current_status[k] == 8 && spr_spriteid[k] == 0x35;
}

void SmwPrepareLocalYoshiRiders(void) {
  if (!SmwLocalCoopRoom() || !g_extra_yoshi_slot || g_local_luigi.mounted ||
      SmwLocalMarioBubbled() || player_current_state || flag_sprites_locked)
    return;
  uint8 k = g_extra_yoshi_slot - 1;
  if (!SmwLocalYoshiAdult(k) || !SmwMarioCanMountYoshi(k))
    return;
  // Mario is landing on the free Yoshi driven by the co-op code. Move the
  // other Yoshi to that code and let the normal sprite pass perform the mount.
  g_extra_yoshi_slot = 0;
  for (int other = 0; other < 12; ++other) {
    bool egg = spr_current_status[other] >= 8 && spr_spriteid[other] == 0x2c &&
               spr_table151c[other] == 0x35;
    if (other != k && (SmwLocalYoshiAdult(other) || egg)) {
      g_extra_yoshi_slot = other + 1;
      break;
    }
  }
  spr_table00c2[k] = 0;
}

static bool SmwYoshiCanWalk(int x, int feet, int direction) {
  int front = x + 8 + direction * 11;
  return !SmwLocalCoopSolid(front, feet - 7) && SmwLocalCoopSolid(front, feet + 5);
}

bool SmwIsExtraLocalYoshi(uint8 k) {
  return SmwLocalCoopRoom() && g_extra_yoshi_slot == k + 1 && SmwLocalYoshiAdult(k);
}

bool SmwStepExtraLocalYoshi(uint8 k) {
  if (!SmwIsExtraLocalYoshi(k))
    return false;
  const LocalCoopActor *actor = &g_local_luigi;
  if (actor->mounted) {
    SetSprXYPos(k, actor->x >> 4, (actor->feet >> 4) - 32);
    spr_table157c[k] = actor->facing_left;
  } else if (!flag_sprites_locked) {
    if (CheckNormalSpriteLevelColl_Floor(k)) {
      int x = (int16)GetSprXPos(k);
      int feet = (int16)GetSprYPos(k) + 32;
      int direction = spr_table157c[k] ? -1 : 1;
      if (!SmwYoshiCanWalk(x, feet, direction) && SmwYoshiCanWalk(x, feet, -direction))
        direction = -direction;
      int speed = spr_decrementing_table163e[k] ? 24 : 12;
      spr_xspeed[k] = SmwYoshiCanWalk(x, feet, direction) ? direction * speed : 0;
      spr_yspeed[k] = 16;
    }
    HandleNormalSpriteGravity(k);
    SetFacingDirectionBasedOnSpeed(k);
    if (spr_xspeed[k])
      ++spr_table1570[k];
    if ((int16)GetSprYPos(k) >= 0x1b0)
      SubOffscreen_Bank01_EraseSprite(k);
  }
  return true;
}

static void SmwLocalLuigiTryMount(LocalCoopActor *actor, int old_feet, bool falling) {
  if (!falling || actor->mounted || actor->held_shell || actor->grounded)
    return;
  for (int k = 0; k < 12; ++k) {
    if (!SmwLocalYoshiAdult(k) || (player_riding_yoshi_flag && spr_table00c2[k] == 1))
      continue;
    int x = (int16)GetSprXPos(k);
    int saddle = (int16)GetSprYPos(k) + 18;
    int feet = saddle + 14;
    if (old_feet > saddle + 5 || (actor->feet >> 4) < saddle - 2 ||
        abs((actor->x >> 4) - x) > 13 ||
        SmwLocalActorBlocked(x, feet, SmwLocalActorHeight(actor) + 14))
      continue;
    g_extra_yoshi_slot = k + 1;
    spr_table00c2[k] = 0;
    actor->mounted = true;
    actor->tongue_timer = 0;
    actor->x = x * kLocalActorScale;
    actor->feet = feet * kLocalActorScale;
    actor->vy = 0;
    actor->grounded = false;
    io_sound_ch2 = 0x1f;
    return;
  }
}

static int SmwLocalYoshiTongueLength(uint8 ticks) {
  return IntMin(32, 4 * IntMin(24 - ticks, ticks));
}

static int SmwLocalYoshiMouthX(const LocalCoopActor *actor) {
  return (actor->x >> 4) + (actor->facing_left ? -8 : 24);
}

static void SmwReleaseLuigiTongueCatch(LocalCoopActor *actor, bool spit) {
  if (!actor->tongue_slot)
    return;
  uint8 k = actor->tongue_slot - 1;
  actor->tongue_slot = actor->swallow_timer = 0;
  if (spr_current_status[k] != 7)
    return;
  spr_current_status[k] = actor->tongue_status;
  if (!spit)
    return;
  SetSprXYPos(k, SmwLocalYoshiMouthX(actor) + (actor->facing_left ? -14 : 4),
              (actor->feet >> 4) - 16);
  SmwLuigiKickShell(actor, k, actor->facing_left, 0);
}

bool SmwDrawLuigiTongueCatch(uint8 k) {
  const LocalCoopActor *actor = &g_local_luigi;
  if (!SmwLocalCoopRoom() || actor->tongue_slot != k + 1 || spr_current_status[k] != 7)
    return false;
  if (actor->tongue_timer)
    ProcessStunnedNormalSprite(k);
  return true;
}

static bool SmwLocalYoshiEatBerry(int x, int y) {
  uint16 tile = SmwLocalBlockAt(x, y);
  if (tile < 0x45 || tile > 0x47)
    return false;
  blocks_xpos = x & ~15;
  blocks_ypos = y & ~15;
  blocks_map16_to_generate = 4;
  misc_current_layer_being_processed = 0;
  GenerateTile();
  GiveCoins_OneCoin();
  io_sound_ch2 = 6;
  return true;
}

static void SmwStepLocalYoshiTongue(LocalCoopActor *actor) {
  if (!actor->mounted) {
    SmwReleaseLuigiTongueCatch(actor, false);
    actor->tongue_timer = 0;
    return;
  }
  bool button = (io_controller_press1_copyp2 | io_controller_press2_copyp2) & 0x40;
  int mouth = SmwLocalYoshiMouthX(actor);
  int y = (actor->feet >> 4) - 18;
  if (actor->swallow_timer) {
    if (button) {
      SmwReleaseLuigiTongueCatch(actor, true);
    } else if (!--actor->swallow_timer) {
      uint8 k = actor->tongue_slot - 1;
      actor->tongue_slot = 0;
      if (spr_current_status[k] == 7) {
        spr_current_status[k] = 0;
        GiveCoins_OneCoin();
      }
    }
    return;
  }
  if (!actor->tongue_timer && button) {
    actor->tongue_timer = 24;
    io_sound_ch3 = 0x21;
  }
  if (!actor->tongue_timer) {
    SmwLocalYoshiEatBerry(mouth, y);
    return;
  }

  int length = SmwLocalYoshiTongueLength(--actor->tongue_timer);
  int tip = mouth + (actor->facing_left ? -length : length);
  if (actor->tongue_slot) {
    int k = actor->tongue_slot - 1;
    if (spr_current_status[k] != 7) {
      actor->tongue_slot = 0;
    } else if (actor->tongue_timer) {
      SetSprXYPos(k, tip - 8, y - 6);
    } else if (spr_spriteid[k] >= 4 && spr_spriteid[k] <= 7 && actor->tongue_status != 8) {
      actor->swallow_timer = 180;
    } else {
      spr_current_status[k] = 0;
      actor->tongue_slot = 0;
      GiveCoins_OneCoin();
      io_sound_ch2 = 6;
    }
    return;
  }

  if (SmwLocalYoshiEatBerry(tip, y)) {
    actor->tongue_timer = (length + 3) / 4;
    return;
  }
  CollInfo clip = {0};
  SetHiLo(&clip.r8, &clip.r0, IntMin(mouth, tip) - 3);
  SetHiLo(&clip.r9, &clip.r1, y - 5);
  clip.r2 = length + 6;
  clip.r3 = 20;  // A ground-height shell can sit below Yoshi's mouth.
  for (int k = 0; k < 12; ++k) {
    if (spr_current_status[k] < 8 || spr_current_status[k] > 10 ||
        spr_spriteid[k] > 0x12 || spr_spriteid[k] == 0x0e || (spr_property_bits1686[k] & 1))
      continue;
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &clip);
    if (StandardSpriteToSpriteCollisionChecks_CheckContact(&clip)) {
      actor->tongue_slot = k + 1;
      actor->tongue_status = spr_current_status[k];
      spr_current_status[k] = 7;
      spr_xspeed[k] = spr_yspeed[k] = 0;
      actor->tongue_timer = IntMax(1, (length + 3) / 4);
      io_sound_ch2 = 6;
      return;
    }
  }
}

static void SmwLocalLuigiSpriteContacts(LocalCoopActor *actor, int old_feet, bool falling, bool run) {
  int feet = actor->feet >> 4;
  CollInfo clip = {0};
  SetHiLo(&clip.r8, &clip.r0, (actor->x >> 4) + 2);
  SetHiLo(&clip.r9, &clip.r1, feet - (actor->power ? 26 : 12));
  clip.r2 = 12;
  clip.r3 = actor->power ? 26 : 12;
  for (int k = 0; k < 12; ++k) {
    int id = spr_spriteid[k];
    int status = spr_current_status[k];
    bool walking_enemy = id <= 0x12 && status == 8;
    bool shell = id >= 4 && id <= 7 && (status == 9 || status == 10);
    bool hazard = walking_enemy || (shell && status == 10) ||
                  (id >= 0x91 && id <= 0x98 && status == 8);
    bool item = id >= 0x74 && id <= 0x78 && status == 8 && !spr_decrementing_table154c[k];
    if ((!hazard && !item && !shell) ||
        (shell && actor->shell_grace && actor->recent_shell == k + 1))
      continue;
    StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &clip);
    if (!StandardSpriteToSpriteCollisionChecks_CheckContact(&clip))
      continue;
    if (item) {
      uint8 power = id == 0x75 ? 3 : id == 0x77 ? 2 : id == 0x74 ? 1 : 0;
      if (power && !actor->power && SmwLocalActorBlocked(actor->x >> 4, feet, 26 + (actor->mounted ? 14 : 0)))
        continue;
      if (power > 1 || !actor->power)
        actor->power = power;
      if (id == 0x76)
        actor->star_timer = 255;
      spr_current_status[k] = 0;
      io_sound_ch1 = 0x0a;
      GivePoints(k, id == 0x78 ? 8 : 4);
      continue;
    }
    int enemy_top = (int16)PAIR16(clip.r11, clip.r5);
    bool stomp = falling && old_feet <= enemy_top + 4 && !(spr_property_bits167a[k] & 2);
    if (shell && status == 9) {
      if (!actor->mounted && !actor->held_shell && run) {
        actor->held_shell = k + 1;
        spr_current_status[k] = 11;
        SmwPositionLuigiShell(actor, k);
      } else {
        SmwLuigiKickShell(actor, k, (actor->x >> 4) >= GetSprXPos(k), 0);
        if (stomp)
          SmwLuigiStompBounce(actor, k, enemy_top);
      }
      return;
    }
    if (shell && stomp && !spr_table187b[k]) {
      CheckPlayerToNormalSpriteColl_01AA0B(k);
      spr_xspeed[k] = spr_yspeed[k] = 0;
      actor->recent_shell = k + 1;
      actor->shell_grace = 10;
      SmwLuigiStompBounce(actor, k, enemy_top);
      return;
    }
    if (walking_enemy && stomp) {
      if (spr_property_bits1686[k] & 0x40) {
        spr_spriteid[k] = kGenericSpriteToSpawnTable[id];
        uint8 palette = spr_table15f6[k] & 0xE;
        InitializeNormalSpriteRAMTables_YXPPCCCTAndPropertyTables(k);
        spr_table15f6[k] = palette | (spr_table15f6[k] & 0xF1);
      } else {
        CheckPlayerToNormalSpriteColl_SetStunnedTimer(k);
      }
      spr_yspeed[k] = 0;
      SmwLuigiStompBounce(actor, k, enemy_top);
      return;
    }
    if (actor->star_timer) {
      if (!(spr_property_bits167a[k] & 2)) {
        spr_current_status[k] = 2;
        spr_yspeed[k] = -48;
        GivePoints(k, 1);
        SpawnContactEffectFromSide(k);
      }
      continue;
    }
    if (actor->invulnerable)
      continue;
    if (actor->mounted) {
      if (SmwHasExtraLocalYoshi()) {
        int mount = g_extra_yoshi_slot - 1;
        spr_decrementing_table163e[mount] = 40;
        spr_xspeed[mount] = actor->facing_left ? -24 : 24;
      }
      actor->mounted = false;
      SmwReleaseLuigiTongueCatch(actor, false);
      actor->invulnerable = 72;
      actor->vy = -64;
      actor->grounded = false;
      io_sound_ch1 = 4;
    } else if (!actor->power) {
      SmwBubbleLocalLuigi(actor);
    } else {
      SmwDropLuigiShell(actor);
      actor->power = actor->takeoff = 0;
      actor->invulnerable = 72;
      io_sound_ch1 = 4;
    }
    return;
  }
}

void SmwStepLocalCoop(void) {
  if (!SmwLocalCoopRoom() || player_current_state || timer_end_level || flag_sprites_locked)
    return;
  LocalCoopActor *actor = &g_local_luigi;
  if (!actor->active) {
    if (!SmwPlaceLocalLuigi())
      return;
    DecompressTo(kGraphicsPtrs(2).ptr, g_rescue_bubble_gfx);
  }

  SmwSpawnLocalRewardCopies();
  if (actor->bubbled) {
    SmwStepRescueBubble(actor);
    return;
  }
  if (actor->invulnerable)
    --actor->invulnerable;
  if (actor->shell_grace)
    --actor->shell_grace;
  if (actor->walk_timer)
    --actor->walk_timer;

  if (actor->star_timer)
    --actor->star_timer;
  if (actor->mounted && (!SmwHasExtraLocalYoshi() ||
      (io_controller_press1_copyp2 & 8) || (io_controller_press2_copyp2 & 0x80))) {
    actor->mounted = false;
    actor->vy = -96;
    actor->grounded = false;
  }

  uint8 hold = io_controller_hold1_copyp2;
  bool run = (hold | io_controller_hold2_copyp2) & 0x40;
  bool jump = hold & 0x80;
  int dir = (hold & 1) - ((hold >> 1) & 1);
  int speed = abs(actor->vx) / kLocalSpeedScale;
  int meter_step = run && actor->grounded && dir && speed >= 35 ? 2 : -1;
  actor->run_meter = IntMax(0, IntMin(actor->run_meter + meter_step, 0x70));
  int cap = run ? (actor->run_meter == 0x70 || actor->takeoff ? 48 : 36) : 20;
  if (dir) {
    int accel = dir * actor->vx < 0 ? 640 : 384;
    actor->vx = SmwApproach(actor->vx, dir * cap * kLocalSpeedScale, accel);
    bool left = dir < 0;
    if (!actor->tongue_timer && left != actor->facing_left) {
      if (actor->mounted)
        actor->yoshi_turn_timer = 8;
      actor->facing_left = left;
    }
  } else if (actor->grounded) {
    actor->vx = SmwApproach(actor->vx, 0, 256);
  }
  if (actor->grounded) {
    bool spin = (io_controller_press2_copyp2 & 0x80) != 0;
    actor->takeoff = 0;
    if ((io_controller_press1_copyp2 & 0x80) || spin) {
      actor->vy = SmwPlayerJumpSpeed(speed, spin);
      if (actor->power == 2 && actor->run_meter == 0x70 && !spin)
        actor->takeoff = 40;
      io_sound_ch2 = spin ? 3 : 1;
    }
  }
  if (!run)
    actor->takeoff = 0;
  if (!actor->grounded) {
    int limit = actor->takeoff ? -22 : actor->power == 2 && jump ? 16 : 64;
    actor->vy = IntMin(actor->vy + (jump ? 3 : 6), limit);
  }
  if (actor->takeoff)
    --actor->takeoff;

  int old_feet = actor->feet >> 4;
  bool falling = actor->vy >= 0;
  SmwSweepLocalActor(actor, false);
  SmwSweepLocalActor(actor, true);
  actor->grounded = actor->vy >= 0 &&
                    SmwLocalActorBlocked(actor->x >> 4, (actor->feet >> 4) + 1, SmwLocalActorHeight(actor));
  speed = abs(actor->vx) / kLocalSpeedScale;
  if (actor->grounded) {
    if (!speed) {
      actor->walk_frame = 0;
    } else if (!actor->walk_timer) {
      actor->walk_frame = SmwNextWalkFrame(actor->walk_frame, actor->power);
      actor->walk_timer = SmwWalkFrameDuration(speed, 0);
    }
  }
  SmwLocalLuigiTryMount(actor, old_feet, falling);
  if (actor->mounted) {
    if (actor->yoshi_turn_timer)
      --actor->yoshi_turn_timer;
    if (!speed)
      actor->yoshi_walk_frame = actor->yoshi_walk_timer = 0;
    else if (!actor->yoshi_walk_timer) {
      actor->yoshi_walk_frame = (actor->yoshi_walk_frame + 1) % 3;
      actor->yoshi_walk_timer = SmwYoshiWalkFrameDuration(speed);
    } else {
      --actor->yoshi_walk_timer;
    }
  }
  SmwStepLocalYoshiTongue(actor);
  SmwLocalLuigiCollectCoins(actor);
  SmwUpdateLuigiShell(actor, run);
  SmwLocalLuigiSpriteContacts(actor, old_feet, falling, run);
  if (!actor->bubbled && (actor->feet >> 4) >= 0x1c0)
    SmwBubbleLocalLuigi(actor);
  if (g_local_mario_bubble.bubbled) {
    if (actor->bubbled) {
      DamagePlayer_Kill();  // Both are down. Finish through the normal death sequence.
    } else {
      SmwParkBubbledMario();
      SmwStepMarioRescueBubble(actor);
    }
  }
}

uint16 SmwLocalCoopCameraFocus(uint16 mario, bool vertical) {
  if (!g_local_luigi.active || g_local_luigi.bubbled || !SmwLocalCoopRoom())
    return mario;
  int luigi = vertical ? (g_local_luigi.feet >> 4) - 32 : g_local_luigi.x >> 4;
  if (g_local_mario_bubble.bubbled)
    return luigi;
  return ((int16)mario + luigi) / 2;
}

int SmwLocalCoopZoomRows(void) {
  if (!SmwLocalCoopBothPlaying())
    return 0;
  int horizontal = abs((int16)player_xpos - (g_local_luigi.x >> 4));
  int vertical = abs((int16)player_ypos - ((g_local_luigi.feet >> 4) - 32));
  int separation = IntMax(horizontal, vertical * 4 / 3);
  return IntMax(0, IntMin(kLocalCoopZoomRows, (separation - 120) / 6));
}

const uint8 *SmwLocalCoopExtraRow(int y) {
  int index = y < 0 ? y + kLocalCoopZoomRows : y - kLocalCoopBaseRows + kLocalCoopZoomRows;
  assert((unsigned)index < countof(g_local_coop_extra_rows));
  return (const uint8 *)g_local_coop_extra_rows[index];
}

static void SmwDrawLocalRescueBubble(Ppu *ppu, uint32 *line, int left, int row) {
  if (row < 0 || row >= 32)
    return;
  int ty = row < 16 ? row : 31 - row;
  for (int col = 0; col < 32; ++col) {
    int x = left + col;
    if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight)
      continue;
    int tx = col < 16 ? col : 31 - col;
    // The native item bubble repeats this 16x16 GFX02 tile with X/Y flips.
    const uint8 *tile = g_rescue_bubble_gfx + (0x20 + (ty / 8) * 16 + tx / 8) * 24;
    int bit = 7 - (tx & 7), r = ty & 7;
    int ink = ((tile[2 * r] >> bit) & 1) | (((tile[2 * r + 1] >> bit) & 1) << 1) |
              (((tile[16 + r] >> bit) & 1) << 2);
    if (ink) {
      uint32 color = ppu->brightnessMult[ink >= 5 ? 31 : 14] << 16 |
                     ppu->brightnessMult[ink >= 5 ? 31 : 24] << 8 |
                     ppu->brightnessMult[31];
      line[x] = color;
    }
  }
}

static void SmwDrawLocalPlayerTileLine(Ppu *ppu, uint32 *line, int left,
                                       const uint8 *tiles, bool facing_left, const uint16 *palette,
                                       const uint16 *obj_palette) {
  for (int col = 0; col < 16; col++) {
    int x = left + col;
    if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
        ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)
      continue;
    int graphic_x = facing_left ? col : 15 - col;
    const uint8 *planes = tiles + (graphic_x >> 3) * 32;
    int shift = 7 - (graphic_x & 7);
    unsigned ink = ((planes[0] >> shift) & 1) | (((planes[1] >> shift) & 1) << 1) |
                   (((planes[16] >> shift) & 1) << 2) | (((planes[17] >> shift) & 1) << 3);
    if (ink) {
      uint16 color = palette && ink >= 6 ? palette[ink - 6] : obj_palette[ink];
      line[x] = ppu->brightnessMult[color & 31] << 16 |
                ppu->brightnessMult[(color >> 5) & 31] << 8 |
                ppu->brightnessMult[(color >> 10) & 31];
    }
  }
}

static void SmwDrawExtraLocalYoshiLine(Ppu *ppu, int y, uint32 *line) {
  if (!ppu->renderBuffer || PPU_forcedBlank(ppu))
    return;
  int k = g_extra_yoshi_slot - 1;
  int row = y - ((int16)GetSprYPos(k) - mirror_current_layer1_ypos);
  if (row < 0 || row >= 34)
    return;
  const LocalCoopActor *luigi = &g_local_luigi;
  int left = (int16)GetSprXPos(k) - mirror_current_layer1_xpos;
  bool facing_left = spr_table157c[k] != 0;
  // The vanilla loader expands GFX33 to 4bpp before the native Yoshi draws.
  const uint8 *graphics = g_ram + 0x8500;
  const uint16 *palette = ppu->cgram + 0x80 + ((spr_table15f6[k] & 0xe) << 3);
  bool moving = luigi->mounted ? luigi->vx != 0 : spr_xspeed[k] != 0;
  unsigned pose = 0;
  if (luigi->mounted) {
    if (luigi->tongue_timer)
      pose = 7;
    else if (luigi->yoshi_turn_timer)
      pose = 3;
    else if (!luigi->grounded)
      pose = luigi->vy < 0 ? 5 : 2;
    else if (moving)
      pose = luigi->yoshi_walk_frame;
  } else if (moving) {
    pose = (spr_table1570[k] >> 2) % 3;
  }
  if (luigi->mounted && luigi->tongue_timer && row >= 12 && row <= 18) {
    int length = SmwLocalYoshiTongueLength(luigi->tongue_timer);
    int mouth = left + (facing_left ? -8 : 24);
    for (int i = 0; i < length; ++i) {
      int x = mouth + (facing_left ? -i : i);
      int radius = i >= length - 4 ? 3 : 1;
      if (abs(row - 15) > radius ||
          x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
          ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)
        continue;
      line[x] = ppu->brightnessMult[31] << 16 | ppu->brightnessMult[10] << 8 | ppu->brightnessMult[14];
    }
  }
  SmwYoshiPose graphics_pose = SmwGetYoshiPose(pose, facing_left);
  if (row >= 16 && row < 32) {
    const uint8 *tiles = graphics + graphics_pose.body_tile * 32 +
                         ((row & 8) ? 512 : 0) + (row & 7) * 2;
    SmwDrawLocalPlayerTileLine(ppu, line, left, tiles, facing_left, NULL, palette);
  }
  int head_row = row - graphics_pose.head_y;
  if (head_row >= 0 && head_row < 16) {
    const uint8 *tiles = graphics + graphics_pose.head_tile * 32 +
                         ((head_row & 8) ? 512 : 0) + (head_row & 7) * 2;
    SmwDrawLocalPlayerTileLine(ppu, line, left + graphics_pose.head_x, tiles, facing_left, NULL, palette);
  }
}

static void SmwDrawLocalActorLine(Ppu *ppu, int y, uint32 *line, const LocalCoopActor *actor,
                                  const uint16 *palette) {
  if (!ppu->renderBuffer || PPU_forcedBlank(ppu))
    return;
  // The head and body are each a 16x16 sprite, with the feet at the bottom.
  int row = y - ((actor->feet >> 4) - 32 - mirror_current_layer1_ypos);
  int left = (actor->x >> 4) - mirror_current_layer1_xpos;
  if (actor->bubbled) {
    SmwDrawLocalRescueBubble(ppu, line, left - 8, row + 2);
    row += 6;
  }
  if (actor->invulnerable && (counter_global_frames & 2))
    return;

  int pose = 66;  // Small player's P-Balloon pose.
  if (!actor->bubbled) {
    if (actor->mounted) {
      pose = actor->yoshi_turn_timer && !actor->tongue_timer ? 0x21 : 0x20;
      row += 14 + (actor->yoshi_walk_frame == 1 && actor->grounded);
    } else if (!actor->grounded) {
      pose = actor->held_shell ? 9 : 11;
    } else {
      pose = actor->walk_frame;
      if (actor->held_shell)
        pose += 7;
      else if (abs(actor->vx) >= 47 * kLocalSpeedScale)
        pose += 4;
      row += SmwWalkBob(actor->power, pose, actor->walk_frame);
    }
    pose += actor->power == 2 ? 0x83 : actor->power ? 0x46 : 0;
  }
  if (row < 0 || row >= 32)
    return;
  unsigned gfx = row < 16 ? kPlayerGFXRt_HeadTilePointerIndex[pose]
                          : kPlayerGFXRt_BodyTilePointerIndex[pose];
  unsigned offset = ((gfx & 0xf7) << 6) + ((gfx & 8) ? 0x4000 : 0);
  // GFX32 stores 16 tiles per row. Each 4bpp tile occupies 32 bytes.
  const uint8 *tiles = kGfx32 + offset + ((row & 8) ? 16 * 32 : 0) + (row & 7) * 2;
  if (actor->power == 2 && row >= 16) {
    // Use the stock cape behind Luigi. An open cape marks a charged takeoff.
    unsigned cape = actor->takeoff ? 0x88 : 0x0a;
    const uint8 *cape_tiles = kGfx32 + cape * 32 + ((row & 8) ? 16 * 32 : 0) + (row & 7) * 2;
    SmwDrawLocalPlayerTileLine(ppu, line, left + (actor->facing_left ? 8 : -8),
                               cape_tiles, actor->facing_left, palette, ppu->cgram + 0x80);
  }
  SmwDrawLocalPlayerTileLine(ppu, line, left, tiles, actor->facing_left, palette, ppu->cgram + 0x80);
}

static bool SmwContinuesAtLevelEdge(const uint16 *layout, int x, int y, int inward, uint16 block) {
  if (block == 0x13d || block == 0x13e) {
    // A horizontal pipe shaft reaches the edge only when both rows continue there.
    int other_y = y + (block == 0x13d ? 16 : -16);
    uint16 other_block = block == 0x13d ? 0x13e : 0x13d;
    if (other_y < 0 || other_y >= 0x1b0 ||
        SmwReadForegroundBlock(layout, x, other_y) != other_block ||
        SmwReadForegroundBlock(layout, inward, other_y) != other_block)
      return false;
  } else if (block != 0x100 && block != 0x03f) {
    return false;
  }
  return SmwReadForegroundBlock(layout, inward, y) == block;
}

static uint16 SmwCastleEntranceEdgeBlock(int x, int y, uint16 block) {
  // The scene ends through the wall just past the door. Extend its masonry,
  // using the phase of the last stone when the row ends partway through it.
  if (x >= kPpuXPixels && block >= 0x73 && block <= 0x81) {
    int delta = (x - kPpuXPixels) / 16;
    if (block <= 0x7b) {
      int stone = block - 0x73;
      return 0x73 + (stone / 3) * 3 + (stone + 1 + delta) % 3;
    }
    return 0x73 + ((y / 16) % 3) * 3 + delta % 3;
  }
  // The grass along the base of this entrance is one continuous Map16 strip.
  return block == 0x109 ? block : 0;
}

static bool SmwWideForegroundTile(int screen_x, int scroll, int y, uint16 *tile) {
  // Resolve the PPU's wrapped horizontal scroll against the level camera.
  int camera_x = (int16)mirror_current_layer1_xpos;
  int world_x = camera_x + ((scroll - camera_x + 256) & 511) - 256 + screen_x;
  y &= 511;
  int world_width = misc_screens_in_lvl * 256;
  if (!world_width || y >= 0x1b0)
    return false;

  const uint16 *layout = GetLayerLayoutPtr(0, misc_level_mode_setting);
  int sample_x = IntMax(0, IntMin(world_x, world_width - 1));
  uint16 block = SmwReadForegroundBlock(layout, sample_x, y);
  if (sample_x != world_x) {
    int inward = sample_x == 0 ? 16 : sample_x - 16;
    bool castle_entrance = world_width == kPpuXPixels && misc_level_mode_setting == 14 &&
                           misc_level_tileset_setting == 1 && !counter_sublevels_entered &&
                           !flag_disable_no_yoshi_intro;
    uint16 entrance_block = castle_entrance ? SmwCastleEntranceEdgeBlock(world_x, y, block) : 0;
    if (entrance_block)
      block = entrance_block;
    else if (!SmwContinuesAtLevelEdge(layout, sample_x, y, inward, block))
      return false;
  }
  const uint16 *tiles;
  if (block >= 307 && block < 315) {
    // Pipe graphics are selected per world column when the game uploads tiles.
    int column = (world_x >> 8) & 3;
    uint16 address = kCalculateRowOrColumnOfTilemapToUpdate_PipeMap16Ptrs[column] + (block - 307) * 8;
    tiles = GetMap16RomAddr(misc_level_tileset_setting < 16 ? 13 : 5, address);
  } else {
    tiles = Lm_GetMap16RomAddr(block);
  }
  *tile = tiles[((world_x & 8) >> 2) | ((y & 8) >> 3)];
  return true;
}

static void SmwConfigureWideLayers(Ppu *ppu) {
  // Presentation only. Camera tracking and sprite activation use the same rules on both peers.
  memset(ppu->wideLeft, 0, sizeof(ppu->wideLeft));
  memset(ppu->wideRight, 0, sizeof(ppu->wideRight));
  bool in_level = misc_game_mode >= 0x13 && misc_game_mode <= 0x15;
  ppu->drawStatusBar = in_level;
  ppu->overworldBackdrop = !g_lunar_magic && misc_game_mode >= 0x0d && misc_game_mode <= 0x0f;
  ppu->wideForegroundTile = NULL;
  ppu->fullWorldForeground = false;
  ppu->wideCandleFlames = false;
  bool coop_room = SmwLocalCoopRoom();
  if ((!ppu->extraLeftRight && !coop_room) || !in_level)
    return;

  // Cluster flames are four periodic sprites anchored to the background artwork.
  ppu->wideCandleFlames = !g_lunar_magic && flag_run_cluster_sprites &&
                          cluster_spr_spriteid[0] == 5 && cluster_spr_spriteid[1] == 5 &&
                          cluster_spr_spriteid[2] == 5 && cluster_spr_spriteid[3] == 5;

  int world_width = misc_screens_in_lvl * 256;
  if (!g_lunar_magic && !(misc_level_layout_flags & 1) &&
      (mirror_bgmode_and_tile_size_setting & 0x17) == 1 &&
      GetLayerLayoutPtr(0, misc_level_mode_setting)) {
    int camera_x = (int16)mirror_current_layer1_xpos;
    int left = IntMin(ppu->extraLeftRight, IntMax(camera_x, 0));
    int right = IntMin(ppu->extraLeftRight, IntMax(world_width - camera_x - kPpuXPixels, 0));
    // The camera can outrun the rolling VRAM tilemap during co-op. Sample
    // the same world data across the entire view, including the zoom margins.
    ppu->wideForegroundTile = SmwWideForegroundTile;
    ppu->fullWorldForeground = coop_room;
    ppu->wideLeft[0] = ppu->wideRight[0] = ppu->extraLeftRight;
    ppu->wideLeft[4] = left;
    ppu->wideRight[4] = right;
  }
  switch (misc_level_mode_setting) {
  case 0: case 10: case 12: case 13: case 14: case 17: case 30:
    // These modes load a background picture for layer 2, rather than level objects.
    ppu->wideLeft[1] = ppu->wideRight[1] = ppu->extraLeftRight;
    break;
  default:
    if (!g_lunar_magic && !(misc_level_layout_flags & 3) &&
        (mirror_bgmode_and_tile_size_setting & 7) == 1) {
      // Keep layer 2 objects inside the native tile upload range.
      int streamed = IntMin(ppu->extraLeftRight, 112);
      int camera_x = (int16)mirror_current_layer2_xpos;
      ppu->wideLeft[1] = IntMin(streamed, IntMax(camera_x, 0));
      ppu->wideRight[1] = IntMin(streamed, IntMax(world_width - camera_x - kPpuXPixels, 0));
    }
    break;
  }
}

static void SmwDrawCoopActorsLine(Ppu *ppu, int y, uint8 *dest, bool draw_yoshi, bool draw_mario) {
  uint32 *line = (uint32 *)dest + ppu->renderOrigin;
  if (draw_yoshi)
    SmwDrawExtraLocalYoshiLine(ppu, y, line);
  const uint16 *palette = kPlayerPalettes + (g_local_luigi.power == 3 ? 30 : 10);
  SmwDrawLocalActorLine(ppu, y, line, &g_local_luigi, palette);
  if (draw_mario)
    SmwDrawLocalActorLine(ppu, y, line, &g_local_mario_bubble, kPlayerPalettes);
}

void SmwDrawPpuFrame(void) {
  SmwConfigureWideLayers(g_ppu);
  SimpleHdma hdma_chans[3];

  Dma *dma = g_dma;

  dma_startDma(dma, mirror_hdmaenable, true);

  SimpleHdma_Init(&hdma_chans[0], &dma->channel[5]);
  SimpleHdma_Init(&hdma_chans[1], &dma->channel[6]);
  SimpleHdma_Init(&hdma_chans[2], &dma->channel[7]);

  int trigger = g_snes->vIrqEnabled ? g_snes->vTimer + 1 : -1;
  bool wide_level = g_ppu->extraLeftRight && g_ppu->drawStatusBar && !g_lunar_magic;
  bool wide_tide = wide_level && flag_layer3_tide_level;
  bool wide_smasher = wide_level && misc_level_tileset_setting == 1 && misc_level_layer3_settings == 2;
  bool coop_room = SmwLocalCoopRoom();
  bool draw_luigi = coop_room && g_local_luigi.active;
  bool draw_extra_yoshi = coop_room && SmwHasExtraLocalYoshi() && spr_spriteid[g_extra_yoshi_slot - 1] == 0x35;
  bool draw_mario_bubble = coop_room && g_local_mario_bubble.bubbled;
  for (int i = 0; i <= 224; i++) {
    if (wide_tide) {
      // The HUD uses Layer 3 with scroll zero. The level IRQ switches to the tide,
      // which has bit 8 set in its horizontal scroll and repeats across both tilemap pages.
      int extra = g_ppu->hScroll[2] & 0x100 ? g_ppu->extraLeftRight : 0;
      g_ppu->wideLeft[2] = g_ppu->wideRight[2] = extra;
    } else if (wide_smasher) {
      int scroll = (int16)mirror_layer3_xpos;
      int tile_y = (i + g_ppu->vScroll[2]) & 511;
      // The slab occupies one tilemap page. Sample through its edge without
      // wrapping the slab back into view or sampling the HUD rows.
      int extra = i > 36 && scroll != 256 && tile_y >= 40 && tile_y < 192 ? g_ppu->extraLeftRight : 0;
      g_ppu->wideLeft[2] = IntMin(extra, IntMax(scroll, 0));
      g_ppu->wideRight[2] = IntMin(extra, IntMax(-scroll, 0));
    }
    ppu_runLine(g_ppu, i);
    if (i && draw_luigi && g_ppu->renderBuffer)
      SmwDrawCoopActorsLine(g_ppu, i - 1, g_ppu->renderBuffer + (i - 1) * g_ppu->renderPitch,
                            draw_extra_yoshi, draw_mario_bubble);
    SimpleHdma_DoLine(&hdma_chans[0]);
    SimpleHdma_DoLine(&hdma_chans[1]);
    SimpleHdma_DoLine(&hdma_chans[2]);
    //    dma_doHdma(snes->dma);
    if (i == trigger) {
      SmwVectorIRQ();
      trigger = g_snes->vIrqEnabled ? g_snes->vTimer + 1 : -1;
    }
  }
  int extra_rows = SmwLocalCoopZoomRows();
  if (extra_rows && g_ppu->wideForegroundTile) {
    // The extra scanlines sample the level tile map outside the native view.
    for (int row = 0; row < extra_rows; ++row) {
      int top_y = row - extra_rows;
      int bottom_y = row + kLocalCoopBaseRows;
      uint8 *top = (uint8 *)g_local_coop_extra_rows[top_y + kLocalCoopZoomRows];
      uint8 *bottom = (uint8 *)g_local_coop_extra_rows[row + kLocalCoopZoomRows];
      ppu_drawWorldRow(g_ppu, top_y, top);
      if (draw_luigi)
        SmwDrawCoopActorsLine(g_ppu, top_y, top, draw_extra_yoshi, draw_mario_bubble);
      ppu_drawWorldRow(g_ppu, bottom_y, bottom);
      if (draw_luigi)
        SmwDrawCoopActorsLine(g_ppu, bottom_y, bottom, draw_extra_yoshi, draw_mario_bubble);
    }
  }
}

void SmwRunOneFrameOfGame(void) {
  if (g_ppu->extraLeftRight)
    PpuResetWideSpritePositions(g_ppu);
  if (*(uint16 *)reset_sprites_y_function_in_ram == 0)
    SmwVectorReset();
  if (!SmwLocalCoopRoom()) {
    SmwDropLuigiShell(&g_local_luigi);
    SmwReleaseLuigiTongueCatch(&g_local_luigi, false);
    g_local_luigi = (LocalCoopActor){0};
    g_local_mario_bubble = (LocalCoopActor){0};
    g_local_reward_count = 0;
    g_extra_yoshi_slot = 0;
  }
  SmwRunOneFrameOfGame_Internal();
  SmwVectorNMI();
}


void LoadStripeImage_UploadToVRAM(const uint8 *pp) {  // 00871e
  while (1) {
    if ((*pp & 0x80) != 0)
      break;
    uint16 vram_addr = pp[0] << 8 | pp[1];
    if (g_lunar_magic)
      vram_addr = LmHook_LoadStripeImage(vram_addr);

    uint8 vmain = __CFSHL__(pp[2], 1);
    uint8 fixed_addr = (uint8)(pp[2] & 0x40) >> 3;
    uint16 num = (swap16(WORD(pp[2])) & 0x3FFF) + 1;
    pp += 4;

    if (fixed_addr) {
      if (vram_addr != 0xffff) {
        uint16 *dst = g_ppu->vram + vram_addr;
        uint16 src_data = WORD(*pp);
        int ctr = (num + 1) >> 1;
        if (vmain) {
          for (int i = 0; i < ctr; i++)
            dst[i * 32] = src_data;
        } else {
          // uhm...?
          uint8 *dst_b = (uint8 *)dst;
          for (int i = 0; i < num; i++)
            dst_b[i + ((i & 1) << 1)] = src_data;
          for (int i = 0; i < num; i += 2)
            dst_b[i + 1] = src_data >> 8;
        }
      }
      pp += 2;
    } else {
      if (vram_addr != 0xffff) {
        uint16 *dst = g_ppu->vram + vram_addr;
        uint16 *src = (uint16 *)pp;
        if (vmain) {
          for (int i = 0; i < (num >> 1); i++)
            dst[i * 32] = src[i];
        } else {
          for (int i = 0; i < (num >> 1); i++)
            dst[i] = src[i];
        }
      }
      pp += num;
    }
  }
}

