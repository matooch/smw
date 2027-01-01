#include <stddef.h>
#include "smw_rtl.h"
#include "ow_mode.h"
#include "ow_look.h"
#include "ow_villager.h"
#include "ow_zones.h"
#include "ow_render.h"
#include "ow_edit.h"
#include "ow_level.h"
#include "ow_folk_game.h"
#include "variables.h"
#include <limits.h>
#include "ow_arena.h"
#include "ow_yoshi_game.h"
#include "ow_armor.h"
#include <time.h>
#include "common_cpu_infra.h"
#include "consts.h"
#include "snes/snes.h"
#include "src/funcs.h"
#include "assets/smw_assets.h"
#include "util.h"

const uint8 *ptr_layer1_data;
const uint8 *ptr_layer2_data;
uint8 ptr_layer2_is_bg;

uint8 *ptr_lo_map16_data;
uint8 *ptr_lo_map16_data_bak;

bool g_lunar_magic;
bool g_simultaneous_coop;
int g_simultaneous_players = 2;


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

// Sprite code also uses offscreen flags for simulation. Never consult local zoom here.
bool SmwSpriteYVisible(int16 y, bool native_visible) {
  return g_ow.active ? y >= -144 && y <= 368 : native_visible;
}

// Extra players draw into temporary OAM. Their signed positions already go
// into CoopTile, so those writes must not replace the main view's positions.
static int16 *SmwWideOamY(OamEnt *tile) {
  unsigned slot = tile - oam_buf;
  if (!g_ow.active || SmwCoopCapturingPlayerTiles() || slot >= countof(g_ppu->wideSpriteY))
    return NULL;
  return &g_ppu->wideSpriteY[slot];
}

void SmwSetOamY(OamEnt *tile, int16 y) {
  int16 *wide = SmwWideOamY(tile);
  if (wide)
    *wide = y;
  tile->ypos = (uint8)y;
}

void SmwHideOamTile(OamEnt *tile) {
  int16 *wide = SmwWideOamY(tile);
  if (wide)
    *wide = INT16_MAX;
  tile->ypos = 0xf0;
}

// Some routines adjust a tile after generic drawing. Only the byte feeds gameplay.
void SmwOffsetOamY(OamEnt *tile, int8 dy) {
  int16 *wide = SmwWideOamY(tile);
  if (wide && *wide != INT16_MAX && (uint8)*wide == tile->ypos)
    *wide += dy;
  tile->ypos += dy;
}

static uint16 SmwReadForegroundBlock(const uint16 *layout, int x, int y) {
  int offset = layout[x >> 8] + (y & ~15) + ((x >> 4) & 15);
  return g_ram[offset] | g_ram[offset + 0x10000] << 8;
}

enum {
  kLocalActorScale = 16,  // The rescue bubble moves in 1/16 pixels.
  // A player this far behind the leader floats back in a bubble.
  kCoopStragglerGap = 384,
  // The camera keeps the leader at most this far right of its focus.
  kCoopLeaderLead = 96,
  // In a vertical level the lowest player floats up to the others when this far below the highest.
  kCoopVerticalGap = 320,
};

// One tile of an extra player's PlayerDraw, which includes its Yoshi. order is its OAM entry (lower is in front).
typedef struct CoopTile {
  int16 x, y;
  uint8 order, chr, flags;
  bool large;
} CoopTile;

enum { kCoopMaxTiles = 24 };

typedef struct CoopPlayer {
  bool active, bubbled;
  uint8 rescue_delay, prev_hold1, prev_hold2;
  int bubble_x, bubble_feet;
  int bubble_vx, bubble_vy, anchor_feet;  // Velocity in 1/256 px per frame; the rescuer's last footing.
  bool had_yoshi;
  uint8 yoshi_color;
  // Carrying another player: carried_by and carrying are a player + 1 (0 = nobody). in_mouth: held by a Yoshi.
  uint8 carried_by, carrying, thrown;  // thrown: frames left of a throw, while the player tumbles without control.
  bool in_mouth;
  bool zoned;  // Zones: this zone lost players on purpose, so SmwStepLocalCoop does not call them back.
  int tile_count;
  CoopTile tiles[kCoopMaxTiles];
  // This frame's dynamic tiles (player head, body and cape, Yoshi head and body, a small extra) as RAM addresses.
  uint16 gfx_ptr[5], gfx_tile7;
} CoopPlayer;

// Player 0 is the native player. The others run through SmwRunExtraPlayers.
static CoopPlayer g_coop[kSmwMaxPlayers];
static bool g_extra_player_died;
// An extra player entered a pipe or door (enter) or left the bonus area (exit): settled once its step or sprite is over.
static int g_pending_enter = -1, g_pending_exit = -1;
// The level end is under way, and the timer has run at some point (a zero timer then means time is up).
static bool g_level_ending, g_timer_seen;
// Fireball slot -> player + 1.
static uint8 g_fire_owner[10];
static bool g_yoshi_thanked;
static uint8 g_stuck_frames;  // Frames in a row that a freeze flag has held the game (CoopStepWatchdog).
// Sprite slot -> carrying player + 1 (0 = nobody). Kept natively, outside g_ram.
static uint8 g_spr_owner[12];
// Set while a normal sprite runs with its target player loaded; g_no_retarget stops nested searches.
// g_bound: the sprite stays with its player (carried, ridden Yoshi, cloud rider) and never retargets.
static bool g_in_sprite, g_no_retarget, g_bound;
static int g_cur_sprite = -1;
// Bounce sprite slot -> the player that hit the block.
static uint8 g_bounce_owner[4];
static bool g_bounce_swapped;
static CoopPlayer *g_capture;
static CollInfo *g_clip_ci;
static uint8 g_clip_copy[6];
static uint8 g_rescue_bubble_gfx[128 * 24];
static uint32 g_local_coop_extra_rows[2 * kLocalCoopExtraRowsMax][kPpuBufferWidth];

// Palette slots 6-15 (BGR555) of players 3 and 4: Luigi's colors with the channels permuted
// (skin and the last entry kept). Players 1 and 2 use the stock Mario and Luigi.
static const uint16 kCoopExtraPalettes[2][10] = {
  {0x4ff9, 0x581d, 0x100a, 0x3c1f, 0x3ce0, 0x7dc5, 0x7e6d, 0x2c18, 0x17f2, 0x03ff},
  {0x67f3, 0x581d, 0x2804, 0x7c0f, 0x00ef, 0x15df, 0x367f, 0x600b, 0x4be5, 0x03ff},
};

#define CTX8(p, var) (*SmwPlayerCtxByte((p), &(var)))
#define CTX16(p, var) (*(uint16 *)SmwPlayerCtxByte((p), &(var)))

// The campaign's co-op runs in every level room, the bosses' too. In the open world it stays off in the boss rooms
// that are not its own arenas: the Mode 7 ones (misc_nmito_use_flag bits 6 and 7), Reznor and the Big Boo boss.
static bool SmwCoopBossRoom(void) {
  if (!g_ow.active)
    return false;
  if (misc_nmito_use_flag & 0xC0)  // Open world: the tilting platform and the hall hold everyone (tickets 084d, 084e).
    return !g_ow.arena;
  for (int k = 0; k < 12; ++k)
    if (spr_current_status[k] && (spr_spriteid[k] == 0xA9 || spr_spriteid[k] == 0xC5))
      return true;
  return false;
}

static bool SmwLocalCoopRoom(void) {
  return g_simultaneous_coop && misc_game_mode == 0x14 && !SmwCoopBossRoom();
}

// The halls of Morton, Roy and Ludwig are 384 pixels wide, with a camera that holds everyone in one view.
static bool CoopHallScrolls(void) {
  return g_ow.active ? OwArenaScrolls() : (misc_nmito_use_flag & 0xC1) == 0xC0;
}

// A vertical level is two screens wide. A boss hall says 255 screens.
static int CoopLevelWidth(void) {
  return misc_level_layout_flags & 1 ? 512 : CoopHallScrolls() ? 384 : misc_nmito_use_flag & 0xC0 ? 256 : misc_screens_in_lvl * 256;
}

// Zooming out needs the level map to draw beyond the screen, which is only done for horizontal levels.
static bool SmwCoopCanZoom(void) {
  return !g_lunar_magic && !(misc_level_layout_flags & 1) && (mirror_bgmode_and_tile_size_setting & 0x17) == 1 &&
         GetLayerLayoutPtr(0, misc_level_mode_setting);
}

// Open world zoom (spike 091, ticket 092): the open world is drawn at this percent of its normal size. Render only:
// it reads no simulation state except to know when a level is on screen, and it writes none.
// SMW_OW_ZOOM=75|66|50 overrides the game menu setting, for tests (read once, at first use).
static int g_ow_zoom_setting = 100;  // The game menu's value in percent; main.c updates it every frame.
static int g_ow_zoom_width = 256;    // The output width in px, from the framing setting; main.c updates it every frame.

void SmwOwSetZoomPct(int pct) {
  if (pct == 100 || pct == 75 || pct == 66 || pct == 50)
    g_ow_zoom_setting = pct;
}

void SmwOwSetZoomWidth(int width) {
  if (width > 0)
    g_ow_zoom_width = width;
}

// The smallest zoom percent that fits the PPU buffer at this output width (ticket 096): a view is at most
// kPpuViewWidth wide, so pct must be at least width * 100 / kPpuViewWidth. Integer ceil; render only.
int SmwOwZoomMinPct(int width) {
  return (width * 100 + kPpuViewWidth - 1) / kPpuViewWidth;
}

// The zoom in percent, eased toward the target by a fixed step per frame (integer Q8): a full change, 100 to 50,
// takes about 8 frames. With the env var set the target never moves, so this is the spike's fixed zoom.
int SmwOwZoomPct(void) {
  static int env_pct = -1;  // 0: no override.
  static int cur_q8 = -1;   // The current zoom in 1/256 percent.
  static int frame = -1;
  if (env_pct < 0) {
    const char *env = getenv("SMW_OW_ZOOM");
    int v = env ? atoi(env) : 0;
    env_pct = v == 75 || v == 66 || v == 50 ? v : 0;
  }
  int target = env_pct ? env_pct : g_ow_zoom_setting;
  // Ticket 096: cap the target at the smallest zoom that fits the buffer at the current framing, or the
  // edge pixels stretch into smeared bands (spike S10). The menu still shows the chosen value.
  int min_pct = SmwOwZoomMinPct(g_ow_zoom_width);
  if (target < min_pct)
    target = min_pct;
  if (cur_q8 < 0)
    cur_q8 = target * 256;  // Start at the target: no easing on the first draw.
  if (frame != snes_frame_counter) {
    frame = snes_frame_counter;
    int step = (100 - 50) * 256 / 8;  // 100 to 50 in about 8 frames.
    int diff = target * 256 - cur_q8;
    cur_q8 += diff > 0 ? IntMin(diff, step) : IntMax(diff, -step);
  }
  return cur_q8 >> 8;
}

static bool SmwOwZoomRoom(void) {
  return OwWorldOn() && SmwOwZoomPct() < 100 && misc_game_mode == 0x14 && SmwCoopCanZoom();
}

static bool CoopTimeUp(void) {
  return g_timer_seen && !(counter_timer_hundreds | counter_timer_tens | counter_timer_ones);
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

static bool CoopAlive(int p) {
  return p == 0 ? !g_coop[0].bubbled : g_coop[p].active && !g_coop[p].bubbled;
}

bool SmwCoopPlayerAlive(int p) {
  return CoopAlive(p);
}

static int CoopAliveCount(void) {
  int n = 0;
  for (int p = 0; p < g_simultaneous_players; ++p)
    n += CoopAlive(p);
  return n;
}

void SmwCoopGiveOneUp(void) {
  if (g_ow_zones) { OwZoneChangeLives(SmwPlayerCtxLoaded(), 1); return; }
  ++player_current_life_count;
}

// The team's reserve: one slot per player and one selection. Select is one gesture at a time, started by the lowest-numbered
// player who presses it: a tap moves to the next occupied slot, a hold drops the selected item above the holder.
enum { kReserveSlots = kSmwMaxPlayers, kReserveHoldFrames = 24 };
static uint8 g_reserve[kReserveSlots];
static int g_reserve_sel = -1, g_select_owner = -1, g_select_hold;
static bool g_select_done;
static uint8 g_select_prev;  // Bit p: player p held Select last frame.

static int CoopNextReserve(int from) {
  int n = g_simultaneous_players;
  for (int i = 1; i <= n; ++i)
    if (g_reserve[(from + i) % n])
      return (from + i) % n;
  return -1;
}

bool SmwCoopStoreReserve(uint8 item) {
  if (!g_simultaneous_coop || !SmwLocalCoopRoom())
    return false;
  for (int s = 0; s < g_simultaneous_players; ++s)
    if (!g_reserve[s]) {
      g_reserve[s] = item;
      if (g_reserve_sel < 0)
        g_reserve_sel = s;
      return true;
    }
  return true;  // Full: the stored items stay.
}

static int CoopX(int p);

// The native drop, from the top of the screen above player p. With no free sprite slot nothing drops.
static bool CoopDropReserve(int p, uint8 item) {
  int k = 11;
  while (k >= 0 && spr_current_status[k])
    --k;
  if (k < 0)
    return false;
  int cam = (int16)mirror_current_layer1_xpos;
  io_sound_ch3 = 12;
  spr_current_status[k] = 8;
  spr_spriteid[k] = item + 115;
  InitializeNormalSpriteRAMTables(k);
  SetSprXPos(k, IntMax(cam + 8, IntMin(CoopX(p), cam + 232)));
  SetSprYPos(k, mirror_current_layer1_ypos + 32);
  ++spr_table1534[k];
  return true;
}

static void CoopStepReserveSelect(void) {
  uint8 held = 0;
  for (int p = 0; p < g_simultaneous_players; ++p)
    held |= (RtlLocalPlayerInput(p) & 4 ? 1 : 0) << p;
  uint8 pressed = held & ~g_select_prev;
  g_select_prev = held;
  if (g_select_owner >= 0) {
    int p = g_select_owner;
    if (!CoopAlive(p) || g_reserve_sel < 0) {
      g_select_owner = -1;
    } else if (held >> p & 1) {
      if (!g_select_done && ++g_select_hold >= kReserveHoldFrames) {
        g_select_done = true;  // Releasing now must not also cycle.
        if (CoopDropReserve(p, g_reserve[g_reserve_sel])) {
          g_reserve[g_reserve_sel] = 0;
          g_reserve_sel = CoopNextReserve(g_reserve_sel);
        }
      }
    } else {
      if (!g_select_done)
        g_reserve_sel = CoopNextReserve(g_reserve_sel);
      g_select_owner = -1;
    }
    return;
  }
  if (g_reserve_sel < 0)
    return;  // Empty: Select does nothing.
  for (int p = 0; p < g_simultaneous_players; ++p)
    if ((pressed >> p & 1) && CoopAlive(p)) {
      g_select_owner = p;
      g_select_hold = 0;
      g_select_done = false;
      return;
    }
}

bool SmwCoopExtraEntered(void) {
  if (!SmwExtraPlayerRunning())
    return false;
  g_pending_enter = SmwPlayerCtxLoaded();
  return true;
}

bool SmwCoopExtraLeavesBonus(void) {
  if (!SmwExtraPlayerRunning())
    return false;
  g_pending_exit = SmwPlayerCtxLoaded();
  return true;
}

int SmwCoopFireballSlot(void) {
  if (!g_coop[1].active || !SmwLocalCoopRoom())
    return -1;
  int owner = SmwPlayerCtxLoaded() + 1, mine = 0, slot = -1;
  for (int k = 9; k >= 0; --k) {
    mine += ext_spr_spriteid[k] == 5 && g_fire_owner[k] == owner;
    if (slot < 0 && !ext_spr_spriteid[k])
      slot = k;
  }
  if (mine >= 2 || slot < 0)
    return -2;
  g_fire_owner[slot] = owner;
  return slot;
}

int SmwCoopFireballOwner(int k) {
  return g_coop[1].active && g_fire_owner[k] ? g_fire_owner[k] - 1 : 0;
}

bool SmwCoopYoshiThanks(void) {
  bool first = !g_yoshi_thanked;
  g_yoshi_thanked |= g_simultaneous_coop;
  return first;
}

static int CoopX(int p) {
  return (int16)CTX16(p, player_xpos);
}

static int CoopY(int p) {
  return (int16)CTX16(p, player_ypos);
}

// Co-op players may leave the screen, so only the level's edges hold them.
bool SmwCoopLevelEdges(uint16 *left, uint16 *right) {
  // A vertical level's camera is held at its screen, and a scrolling boss hall keeps everyone in the one view they share.
  if (!SmwLocalCoopRoom() || misc_level_layout_flags & 1 || CoopHallScrolls())
    return false;
  *left = 0;
  *right = CoopLevelWidth() - 256;
  return true;
}

// The lowest camera position, so falls are judged against the level, or -1 outside co-op.
int SmwCoopLowestCameraY(void) {
  if (!SmwLocalCoopRoom())
    return -1;
  return misc_level_layout_flags & 1 ? (camera_last_screen_vert - 1) << 8 : 0xc0;
}

// One axis of a floaty spring: pos in 1/16 px, vel in 1/256 px per frame.
static void SmwFloatBubbleAxis(int *pos, int *vel, int target) {
  *vel += (target * kLocalActorScale - *pos) / 4;
  *vel -= *vel / 8;
  *vel = IntMax(-48 * 16, IntMin(*vel, 48 * 16));  // 3 px per frame.
  *pos += *vel / 16;
}

// The bubble drifts after its rescuer and bobs, without copying every jump: it keeps to the height of the
// rescuer's last footing, a short jump above it, and stays in view.
static bool SmwMoveRescueBubble(CoopPlayer *cp, int rescuer) {
  int feet = CoopY(rescuer) + 32;
  if (!CTX8(rescuer, player_in_air_flag) || !cp->anchor_feet)
    cp->anchor_feet = feet;
  int side = CTX8(rescuer, player_facing_direction) ? 1 : -1;
  int bob = abs((int)(snes_frame_counter & 127) - 64) / 8 - 4;
  int cam_x = (int16)mirror_current_layer1_xpos, cam_y = (int16)mirror_current_layer1_ypos;
  int target_x = IntMax(cam_x + 8, IntMin(CoopX(rescuer) + side * 28, cam_x + 232));
  target_x = IntMax(0, IntMin(target_x, CoopLevelWidth() - 16));
  int target_feet = IntMax(cam_y + 56, IntMin(cp->anchor_feet - 40 + bob, cam_y + 216));
  SmwFloatBubbleAxis(&cp->bubble_x, &cp->bubble_vx, target_x);
  SmwFloatBubbleAxis(&cp->bubble_feet, &cp->bubble_vy, target_feet);
  if (cp->rescue_delay) {
    --cp->rescue_delay;
    return false;
  }
  return true;
}

bool SmwLocalMarioBubbled(void) {
  return g_coop[0].bubbled && SmwLocalCoopRoom();
}

static void SmwParkBubbledMario(void) {
  // Keep the native player out of sprite hitboxes while the others play the room.
  int x = (int16)player_xpos;
  for (int p = 1; p < g_simultaneous_players; ++p)
    if (CoopAlive(p)) {
      x = CoopX(p);
      break;
    }
  player_xpos = player_current_xpos = x;
  player_ypos = player_current_ypos = -512;
  player_on_screen_pos_y = 0x200;
  player_relative_position_needed_to_scroll_screen = 128;
}

static void SmwPlaceRescuedPlayer(int p, int x, int feet) {
  CTX16(p, player_xpos) = CTX16(p, player_current_xpos) = x;
  CTX16(p, player_ypos) = CTX16(p, player_current_ypos) = feet - 32;
  CTX8(p, player_sub_xpos) = CTX8(p, player_sub_ypos) = CTX8(p, player_sub_xspeed) = 0;
  CTX8(p, player_xspeed) = 0;
}

static void CoopSwapTo(int p);

// keep: the player only fell behind, so they hold on to their power-up and Yoshi.
static void SmwBubblePlayer(int p, bool keep) {
  CoopPlayer *cp = &g_coop[p];
  int other = 0;
  while (other == p || !CoopAlive(other))
    ++other;
  // Bring the player back into view after a pit fall or a hit near the edge.
  int x = IntMax(0, IntMin(CoopX(p), CoopLevelWidth() - 16));
  if (keep)
    x = IntMax(x, mirror_current_layer1_xpos + 16);  // Start at the screen edge so they rejoin quickly.
  int feet = IntMin(CoopY(p) + 32, CoopY(other) + 32 + 16);
  *cp = (CoopPlayer){.active = cp->active, .bubbled = true, .rescue_delay = 20,
                     .bubble_x = x * kLocalActorScale, .bubble_feet = feet * kLocalActorScale};
  // The slot is claimed each frame (stray flag = last frame's claim), so either may be the current one.
  uint8 yoshi = CTX8(p, sprites_yoshi_slot_index) ? CTX8(p, sprites_yoshi_slot_index) : CTX8(p, yoshi_stray_yoshi_flag);
  if (keep && !g_ow.active && CTX8(p, player_riding_yoshi_flag) && yoshi) {  // In the open world it waits where it is.
    // Yoshi waits with the rider and comes back with them.
    cp->had_yoshi = true;
    cp->yoshi_color = spr_table15f6[yoshi - 1];
    spr_current_status[yoshi - 1] = 0;
  } else if (CTX8(p, player_riding_yoshi_flag) && yoshi) {
    spr_table00c2[yoshi - 1] = 0;
    spr_xspeed[yoshi - 1] = 0;
  }
  // The game may be held for this player: a Yoshi growing, or a power-up animation. Nobody is left to end that.
  if (!g_ow.active) {
    if (cp->had_yoshi && growing_yoshi_timer)
      growing_yoshi_timer = player_freeze_player_flag = flag_sprites_locked = 0;
    if (CTX8(p, player_current_state) >= 1 && CTX8(p, player_current_state) <= 4)
      flag_sprites_locked = 0;
  }
  // A bubbled player is not drawn, so a stale claim must not draw whatever lives in that slot.
  CTX8(p, sprites_yoshi_slot_index) = CTX8(p, yoshi_stray_yoshi_flag) = 0;
  CTX8(p, yoshi_carry_over_levels_flag) = 0;
  for (int k = 0; k < 12; ++k)
    if (g_spr_owner[k] == p + 1 && spr_current_status[k] == 11) {
      spr_current_status[k] = 9;
      g_spr_owner[k] = 0;
    }
  CTX8(p, player_carrying_something_flag1) = CTX8(p, player_carrying_something_flag2) = 0;
  CTX8(p, player_riding_yoshi_flag) = CTX8(p, player_relative_yposition_during_screen_shake) = 0;
  CTX8(p, player_current_state) = 0;
  if (!keep) {
    CTX8(p, player_current_power_up) = 0;
    if (g_ow_zones) OwZoneChangeLives(p, -1);  // The campaign's lives are the team's: only everyone down costs one.
  }
  CTX8(p, player_spin_jump_flag) = CTX8(p, player_cape_flying_phase) = 0;
  CTX8(p, player_climbing_flag) = CTX8(p, player_ducking_flag) = CTX8(p, player_sliding_on_ground) = 0;
  CTX8(p, timer_inflate_from_pballoon) = CTX8(p, timer_player_has_pballoon) = 0;
  CTX8(p, flag_cape_to_sprite_interaction) = 0;
  CTX8(p, player_xspeed) = CTX8(p, player_yspeed) = 0;
  if (p == 0)
    SmwParkBubbledMario();
  io_sound_ch1 = 0x0f;
}

bool SmwTryBubbleCurrentPlayer(void) {
  if (!SmwLocalCoopRoom())
    return false;
  if (SmwExtraPlayerRunning()) {
    // An extra never starts the death sequence. Once the level is ending or the first player is dead, the hit is ignored.
    if (!timer_end_level && CTX8(0, player_current_state) != 9)
      g_extra_player_died = true;  // Decided once the step or sprite is over.
    return true;
  }
  if (player_current_state == 9 || timer_end_level)
    return false;
  bool others = false;
  for (int p = 1; p < g_simultaneous_players; ++p)
    others |= CoopAlive(p);
  if (CoopTimeUp() || !others) {
    if (g_coop[0].bubbled) {
      SmwPlaceRescuedPlayer(0, g_coop[0].bubble_x >> 4, g_coop[0].bubble_feet >> 4);
      g_coop[0].bubbled = false;
    }
    return false;
  }
  if (!g_coop[0].bubbled)
    SmwBubblePlayer(0, false);
  return true;
}

// Seats the loaded player on a new Yoshi and claims its slot, so the Yoshi runs with its rider from the start.
static void CoopSpawnMountedYoshi(void) {
  bool was_yoshi[12];
  for (int k = 0; k < 12; ++k)
    was_yoshi[k] = spr_current_status[k] && spr_spriteid[k] == 0x35;
  SpawnMountedYoshiOnLevelLoad();
  for (int k = 0; k < 12; ++k)
    if (!was_yoshi[k] && spr_current_status[k] && spr_spriteid[k] == 0x35)
      sprites_yoshi_slot_index = yoshi_stray_yoshi_flag = k + 1;
}

static void SmwStepRescueBubble(int p) {
  CoopPlayer *cp = &g_coop[p];
  int rescuer = -1, best = 0;
  for (int q = 0; q < g_simultaneous_players; ++q) {
    int distance = abs(CoopX(q) - (cp->bubble_x >> 4));
    if (q != p && CoopAlive(q) && (rescuer < 0 || distance < best)) {
      rescuer = q;
      best = distance;
    }
  }
  if (rescuer < 0)
    return;
  int x = CoopX(rescuer), y = CoopY(rescuer);
  if (!SmwMoveRescueBubble(cp, rescuer) ||
      !CTX8(rescuer, player_in_air_flag))
    return;
  // The rescuer's box against the 28x28 bubble.
  int height = CTX8(rescuer, player_current_power_up) ? 26 : 12;
  int bubble_left = (cp->bubble_x >> 4) - 6, bubble_top = (cp->bubble_feet >> 4) - 32;
  if (x + 2 >= bubble_left + 28 || x + 14 <= bubble_left ||
      y + 32 - height >= bubble_top + 28 || y + 32 <= bubble_top)
    return;
  cp->bubbled = false;
  SmwPlaceRescuedPlayer(p, x, y + 32);
  CTX8(p, player_yspeed) = -48;
  CTX8(p, player_in_air_flag) = 11;
  CTX8(p, player_current_pose) = 11;
  CTX8(p, player_facing_direction) = CTX8(rescuer, player_facing_direction);
  CTX8(p, timer_player_hurt) = 72;
  io_sound_ch1 = 0x19;
  if (cp->had_yoshi) {
    cp->had_yoshi = false;
    int home = SmwPlayerCtxLoaded();
    CoopSwapTo(p);
    yoshi_current_yoshi_color = cp->yoshi_color;
    CoopSpawnMountedYoshi();
    CoopSwapTo(home);
  }
}

// Players carry each other: a ducking player is picked up by holding Y (or X) against them, or caught by a ridden
// Yoshi's tongue. Letting go of Y throws them forward, up with Up held, or sets them down with Down held; Y again
// spits them out of Yoshi's mouth. A thrown player tumbles, ducked, without control for a moment, and slides to a
// stop like a P-switch. A held player gets free by jumping.
enum { kCarryThrowFrames = 40, kCarryKickSpeed = 0x30, kCarryUpSpeed = -0x60 };
enum { kReleaseDrop, kReleaseKick, kReleaseUp, kReleaseEscape };

static bool CoopCanBeCarried(int p) {
  CoopPlayer *cp = &g_coop[p];
  return CoopAlive(p) && !cp->carried_by && !cp->carrying && !cp->thrown && !CTX8(p, player_current_state) &&
         CTX8(p, player_ducking_flag) && !CTX8(p, player_in_air_flag) && !CTX8(p, player_riding_yoshi_flag);
}

static void CoopPlaceCarried(int p) {
  CoopPlayer *cp = &g_coop[p];
  int c = cp->carried_by - 1, side = CTX8(c, player_facing_direction) ? 1 : -1;
  int x = IntMax(0, IntMin(CoopX(c) + side * (cp->in_mouth ? 20 : 12), CoopLevelWidth() - 16));
  CTX16(p, player_xpos) = CTX16(p, player_current_xpos) = x;
  CTX16(p, player_ypos) = CTX16(p, player_current_ypos) = CoopY(c) - (cp->in_mouth ? 0 : 6);
  CTX8(p, player_sub_xpos) = CTX8(p, player_sub_ypos) = CTX8(p, player_sub_xspeed) = 0;
  CTX8(p, player_xspeed) = CTX8(p, player_yspeed) = 0;
  CTX8(p, player_in_air_flag) = 0;
  CTX8(p, player_ducking_flag) = 1;
  CTX8(p, player_facing_direction) = CTX8(c, player_facing_direction);
}

static void CoopReleaseCarried(int p, int how) {
  CoopPlayer *cp = &g_coop[p];
  int c = cp->carried_by - 1, side = CTX8(c, player_facing_direction) ? 1 : -1;
  int x = CoopX(c) + side * (how == kReleaseDrop ? 14 : cp->in_mouth ? 24 : 16);
  CTX16(p, player_xpos) = CTX16(p, player_current_xpos) = IntMax(0, IntMin(x, CoopLevelWidth() - 16));
  CTX16(p, player_ypos) = CTX16(p, player_current_ypos) = CoopY(c) - (how == kReleaseDrop ? 0 : 4);
  int xspeed = how == kReleaseKick ? side * kCarryKickSpeed + (int8)CTX8(c, player_xspeed) / 4
             : how == kReleaseUp ? (int8)CTX8(c, player_xspeed) : 0;
  CTX8(p, player_xspeed) = (uint8)IntMax(-0x38, IntMin(xspeed, 0x38));
  CTX8(p, player_yspeed) = (uint8)(how == kReleaseUp ? kCarryUpSpeed : how == kReleaseKick ? -0x18 :
                                   how == kReleaseEscape ? -0x30 : 0);
  CTX8(p, player_in_air_flag) = how == kReleaseDrop ? 0 : 11;
  CTX8(p, player_ducking_flag) = how != kReleaseEscape;
  cp->thrown = how == kReleaseKick || how == kReleaseUp ? kCarryThrowFrames : 0;
  cp->carried_by = 0;
  cp->in_mouth = false;
  g_coop[c].carrying = 0;
  if (how == kReleaseKick || how == kReleaseUp) {
    CTX8(c, timer_display_player_kicking_pose) = 8;
    io_sound_ch1 = 3;  // The shell kick.
  }
}

static uint16 g_carry_prev_pad[kSmwMaxPlayers], g_bubble_prev_pad[kSmwMaxPlayers];

static void CoopStepCarry(void) {
  uint16 pad[kSmwMaxPlayers], pressed[kSmwMaxPlayers];
  for (int p = 0; p < g_simultaneous_players; ++p) {
    pad[p] = RtlLocalPlayerInput(p);
    pressed[p] = pad[p] & ~g_carry_prev_pad[p];
    g_carry_prev_pad[p] = pad[p];
  }
  enum { kJump = 0x101, kGrab = 0x202, kUp = 0x10, kDown = 0x20 };
  for (int p = 0; p < g_simultaneous_players; ++p) {
    CoopPlayer *cp = &g_coop[p];
    if (!cp->carried_by)
      continue;
    int c = cp->carried_by - 1;
    if (!CoopAlive(c) || !CoopAlive(p) || CTX8(c, player_current_state) || CTX8(p, player_current_state) ||
        cp->in_mouth != (CTX8(c, player_riding_yoshi_flag) != 0))
      CoopReleaseCarried(p, kReleaseDrop);
    else if (pressed[p] & kJump)
      CoopReleaseCarried(p, kReleaseEscape);
    else if (cp->in_mouth ? (pressed[c] & kGrab) != 0 : !(pad[c] & kGrab))
      CoopReleaseCarried(p, cp->in_mouth || !(pad[c] & (kUp | kDown)) ? kReleaseKick : pad[c] & kUp ? kReleaseUp : kReleaseDrop);
  }
  for (int c = 0; c < g_simultaneous_players; ++c) {
    CoopPlayer *cc = &g_coop[c];
    bool yoshi = CTX8(c, player_riding_yoshi_flag) != 0;
    if (!CoopAlive(c) || cc->carrying || cc->carried_by || cc->thrown || CTX8(c, player_current_state) ||
        !(yoshi ? pressed[c] & kGrab : pad[c] & kGrab) ||
        (!yoshi && (CTX8(c, player_carrying_something_flag1) | CTX8(c, player_carrying_something_flag2))))
      continue;
    int side = CTX8(c, player_facing_direction) ? 1 : -1;
    for (int t = 0; t < g_simultaneous_players; ++t) {
      int dx = (CoopX(t) - CoopX(c)) * side, dy = CoopY(t) - CoopY(c);
      if (t == c || !CoopCanBeCarried(t) || abs(dy) >= 20 || (yoshi ? dx < 4 || dx > 48 : abs(dx) >= 14))
        continue;
      g_coop[t].carried_by = c + 1;
      g_coop[t].in_mouth = yoshi;
      cc->carrying = t + 1;
      if (!yoshi)
        CTX8(c, timer_display_player_pick_up_pose) = 8;
      break;
    }
  }
  for (int p = 0; p < g_simultaneous_players; ++p) {
    CoopPlayer *cp = &g_coop[p];
    if (cp->thrown && (--cp->thrown < kCarryThrowFrames - 8) && !CTX8(p, player_in_air_flag) && !CTX8(p, player_xspeed))
      cp->thrown = 0;  // Landed and stopped.
    if (cp->carried_by)
      CoopPlaceCarried(p);
  }
  // The first player's own controls, while carried or thrown: none, but Down to stay ducked.
  if (g_coop[0].carried_by || g_coop[0].thrown) {
    io_controller_hold1 = g_coop[0].thrown ? 4 : 0;
    io_controller_hold2 = io_controller_press1 = io_controller_press2 = 0;
  }
}

bool SmwLocalMarioCarried(void) {
  return g_simultaneous_coop && g_coop[0].carried_by && SmwLocalCoopRoom();
}

bool SmwLocalMarioInMouth(void) {
  return SmwLocalMarioCarried() && g_coop[0].in_mouth;
}

static void CoopMoveFirstTo(int p);

// The level's Map16 tile at this point; 0 where there is none.
static uint16 CoopTileAt(int x, int y) {
  const uint16 *layout = GetLayerLayoutPtr(0, misc_level_mode_setting);
  if (misc_nmito_use_flag & 0xC0 || !layout || x < 0 || x >= CoopLevelWidth() || y < 0)
    return 0;
  if (!(misc_level_layout_flags & 1))
    return y >= 27 * 16 ? 0 : SmwReadForegroundBlock(layout, x, y);
  if (y >= misc_screens_in_lvl * 256)
    return 0;
  int offset = layout[y >> 8] + (x >> 8) * 256 + (y & 0xf0) + (x >> 4 & 15);
  return g_ram[offset] | g_ram[offset + 0x10000] << 8;
}

// Whether the level is solid at this point (Map16 page 1, but its ledges can be passed from below).
static bool CoopSolidAt(int x, int y) {
  uint16 tile = CoopTileAt(x, y);
  return x < 0 || x >= CoopLevelWidth() || (tile >= 0x111 && tile < 0x16e);
}

// Whether someone can stand beside the first player at this x: not in a wall, and over ground if they are.
static bool CoopCanStartAt(int x) {
  int feet = (int16)player_ypos + 32;
  return !CoopSolidAt(x + 8, feet - 8) &&
         (CoopTileAt((int16)player_xpos + 8, feet + 8) < 0x100 || CoopTileAt(x + 8, feet + 8) >= 0x100);
}

// Called when the first player first stands in a room: everyone is placed at the entrance, keeping their power-up
// and the Yoshi they carried in (and anyone who was in a bubble is back).
static void SmwActivateExtraPlayers(void) {
  static const int kStartOffsets[kSmwMaxPlayers] = {0, 20, -20, 40, -40, 60, -60, 80};
  DecompressTo(kGraphicsPtrs(2).ptr, g_rescue_bubble_gfx);
  memset(g_coop, 0, sizeof(g_coop));
  memset(g_spr_owner, 0, sizeof(g_spr_owner));
  memset(g_fire_owner, 0, sizeof(g_fire_owner));
  int players = OwZoneSlots();  // Zones: only those who came along.
  g_coop[0].zoned = players < g_simultaneous_players;
  for (int p = 1; p < players; ++p) {
    uint8 power = CTX8(p, player_current_power_up), carry = CTX8(p, yoshi_carry_over_levels_flag);
    uint8 color = CTX8(p, yoshi_current_yoshi_color);
    SmwPlayerCtxClear(p);
    CTX8(p, player_current_power_up) = power;
    CTX8(p, yoshi_current_yoshi_color) = color;
    int x = IntMax(0, IntMin((int16)player_xpos + kStartOffsets[p], CoopLevelWidth() - 16));
    if (!g_ow.active && !CoopCanStartAt(x))
      x = (int16)player_xpos;
    CTX16(p, player_xpos) = CTX16(p, player_current_xpos) = x;
    CTX16(p, player_ypos) = CTX16(p, player_current_ypos) = player_ypos;
    CTX8(p, player_facing_direction) = player_facing_direction;
    CTX8(p, player_in_air_flag) = 1;
    g_coop[p].active = true;
    CTX8(p, yoshi_carry_over_levels_flag) = carry;
    if (carry && !flag_prevent_yoshi_carry_over) {  // Else their Yoshi waits outside the castle, as the first player's.
      CoopSwapTo(p);
      CoopSpawnMountedYoshi();
      CoopSwapTo(0);
    }
  }
}

// Leaving a room or the level: the next room places the group anew. A rider waiting in a bubble keeps their Yoshi.
static void SmwCoopLeaveRoom(void) {
  if (!g_coop[1].active)
    return;
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (g_coop[p].had_yoshi) {
      CTX8(p, yoshi_carry_over_levels_flag) = 1;
      CTX8(p, yoshi_current_yoshi_color) = g_coop[p].yoshi_color;
    }
  memset(g_coop, 0, sizeof(g_coop));
  g_pending_enter = g_pending_exit = -1;
  g_level_ending = g_timer_seen = g_extra_player_died = false;
}

// The buttons each player pressed this frame, for what any player of the campaign may do.
static uint16 g_new_buttons[kSmwMaxPlayers];

bool SmwCoopAnyPressed(uint16 buttons) {
  bool any = false;
  for (int p = 0; g_simultaneous_coop && !g_ow.active && p < g_simultaneous_players; ++p)
    any |= (g_new_buttons[p] & buttons) != 0;
  return any;
}

// The campaign's co-op can leave any level, finished or not: Select while paused, or Start and Select held together,
// which also works when a message or a freeze keeps the game from pausing. Called first in every level frame.
bool SmwCoopLeaveLevel(void) {
  enum { kSelect = 4, kStartSelect = 12 };
  if (!g_simultaneous_coop || g_ow.active)
    return false;
  bool leave = false;
  for (int p = 0; p < g_simultaneous_players; ++p) {
    uint16 pad = RtlLocalPlayerInput(p);
    g_new_buttons[p] = pad & ~g_bubble_prev_pad[p];
    g_bubble_prev_pad[p] = pad;
    leave |= (pad & kStartSelect) == kStartSelect || (flag_pause && (g_new_buttons[p] & kSelect));
  }
  if (!leave || player_current_state == 9)
    return false;
  misc_exit_level_action = 0x80;
  ++counter_enemy_rollcall_screen;
  misc_game_mode = 11;
  return true;
}

// What makes a new checkpoint worth more than the last one: the level, the map, what everyone has, and where they are to
// the nearest screen. Clocks and small steps don't count.
uint32 SmwCoopProgress(void) {
  if ((misc_game_mode != 0x14 && misc_game_mode != 0x0E) || player_current_state == 9)
    return 0;
  uint32 hash = 2166136261u;
#define X(v) hash = (hash ^ (uint32)(v)) * 16777619u
  X(misc_game_mode); X(ow_level_number_lo); X(counter_sublevels_entered); X(player_current_life_count);
  X(player_current_coin_count); X(counter_yoshi_coins_collected);
  for (int i = 0; i < 96; ++i) X(ow_level_tile_settings[i]);
  for (int i = 0; i < 15; ++i) X(ow_event_flags[i]);
  for (int p = 0; p < g_simultaneous_players; ++p) {
    X(CTX8(p, player_current_power_up)); X(CTX8(p, yoshi_carry_over_levels_flag)); X(g_reserve[p]);
    if (misc_game_mode == 0x14 && CoopAlive(p)) X((CoopX(p) >> 8) * 256 + (CoopY(p) >> 8));
  }
#undef X
  return hash | 1;
}

// Something may leave a freeze flag set with nobody to clear it. No native freeze but the ends of a level lasts this
// long, so then the game goes on. It also frees a saved game that was frozen before.
static void CoopStepWatchdog(void) {
  enum { kStuckFrames = 250 };
  if (g_ow.active || !(flag_sprites_locked | player_freeze_player_flag) || player_current_state >= 9 ||
      timer_end_level || timer_end_level_via_keyhole) {
    g_stuck_frames = 0;
    return;
  }
  if (++g_stuck_frames < kStuckFrames)
    return;
  g_stuck_frames = 0;
  flag_sprites_locked = player_freeze_player_flag = 0;
  growing_yoshi_timer = yoshi_egg_lay_timer = flag_lrscroll_flag = 0;
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (CTX8(p, player_current_state) >= 1 && CTX8(p, player_current_state) <= 4)
      CTX8(p, player_current_state) = 0;
}

void SmwStepLocalCoop(void) {
  if (!SmwLocalCoopRoom())
    return;
  CoopStepWatchdog();
  if (counter_timer_hundreds | counter_timer_tens | counter_timer_ones)
    g_timer_seen = true;
  if (!timer_end_level)
    g_level_ending = false;
  if (player_current_state || timer_end_level || flag_sprites_locked)
    return;
  if (!g_coop[1].active && !g_coop[0].zoned)
    SmwActivateExtraPlayers();
  CoopStepReserveSelect();
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (g_coop[p].bubbled)
      SmwStepRescueBubble(p);
  // L or R (in the open world Up + A): a player takes a bubble by choice, keeping their power-up and Yoshi.
  for (int p = 0; p < g_simultaneous_players; ++p) {
    uint16 pad = RtlLocalPlayerInput(p), pressed = g_ow.active ? pad & ~g_bubble_prev_pad[p] : g_new_buttons[p];
    g_bubble_prev_pad[p] = pad;
    if ((g_ow.active ? (pad & 0x10) && (pressed & 0x100) : (pressed & 0xC00) != 0) && CoopAlive(p) && CoopAliveCount() > 1 && !CTX8(p, player_current_state) &&
        !g_coop[p].carried_by)
      SmwBubblePlayer(p, true);
  }
  CoopStepCarry();
  int leader = INT_MIN;
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (CoopAlive(p))
      leader = IntMax(leader, CoopX(p));
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (CoopAlive(p) && CoopAliveCount() > 1 && !CTX8(p, player_current_state) &&
        !g_ow.active && leader - CoopX(p) > kCoopStragglerGap)
      SmwBubblePlayer(p, true);
  if (!g_ow.active && (misc_level_layout_flags & 1) && CoopAliveCount() > 1) {
    int lowest = -1, top = INT_MAX;
    for (int p = 0; p < g_simultaneous_players; ++p)
      if (CoopAlive(p)) {
        top = IntMin(top, CoopY(p));
        if (lowest < 0 || CoopY(p) > CoopY(lowest))
          lowest = p;
      }
    if (CoopY(lowest) - top > kCoopVerticalGap && !CTX8(lowest, player_current_state))
      SmwBubblePlayer(lowest, true);
  }
  if (g_coop[0].bubbled)
    SmwParkBubbledMario();
}

static uint8 SmwReverseBits(uint8 v) {
  uint8 r = 0;
  for (int i = 0; i < 8; ++i, v >>= 1)
    r = r << 1 | (v & 1);
  return r;
}

// Sprites that stay with the player who started riding or bouncing on them (cloud, springboard).
static bool CoopSticky(uint8 k) {
  return spr_current_status[k] == 8 && ((spr_spriteid[k] == 0x87 && spr_table00c2[k]) ||
                                        (spr_spriteid[k] == 0x2F && spr_decrementing_table1540[k]));
}

static void CoopSyncOwners(int p) {
  for (int k = 0; k < 12; ++k) {
    if (spr_current_status[k] != 11 && !CoopSticky(k))
      g_spr_owner[k] = 0;
    else if (!g_spr_owner[k] && spr_current_status[k] == 11)
      g_spr_owner[k] = p + 1;
  }
}

// The first player's position picks the exit of a pipe or door and carries the level end, so it moves to whoever
// triggered them (and is back from a bubble).
static void CoopMoveFirstTo(int p) {
  player_xpos = player_current_xpos = CoopX(p);
  player_ypos = player_current_ypos = CoopY(p);
  player_sub_xpos = player_sub_ypos = player_sub_xspeed = player_xspeed = 0;
  player_facing_direction = CTX8(p, player_facing_direction);
  if (!g_ow.active && (misc_nmito_use_flag & 0xC0) == 0x80 && p) {
    player_in_air_flag = CTX8(p, player_in_air_flag);
    player_on_tilting_platform_xpos = CTX16(p, player_on_tilting_platform_xpos);
    player_on_tilting_platform_ypos = CTX16(p, player_on_tilting_platform_ypos);
  }
  g_coop[0].bubbled = false;
}

// Puts the first player back after extra player p ran, then settles what it did: a pipe, door or bonus exit takes
// the group along, a goal reached ends the level for all, and a death bubbles the player.
static void SmwEndExtraPlayer(int p) {
  CoopSyncOwners(p);
  SmwPlayerCtxStore(p);
  SmwPlayerCtxLoad(0);
  if (g_pending_enter >= 0 || g_pending_exit >= 0) {
    bool enter = g_pending_enter >= 0;
    CoopMoveFirstTo(enter ? g_pending_enter : g_pending_exit);
    g_pending_enter = g_pending_exit = -1;
    if (enter)
      IncrementSublevelsEnteredAndPrepareToLoadSublevel();
    else
      PlayerState00_LevelFinished(0xB, 1);
    return;
  }
  if (p > 0 && timer_end_level && !g_level_ending && !g_ow.arena) {
    g_level_ending = true;
    if (player_current_state != 9)
      CoopMoveFirstTo(p);
  }
  if (!g_extra_player_died)
    return;
  g_extra_player_died = false;
  if (CoopTimeUp() || CoopAliveCount() == 1) {
    CTX8(p, player_current_power_up) = 0;
    g_coop[p].bubbled = true;
    DamagePlayer_Kill();  // Everyone is down. The normal death sequence charges the life.
  } else {
    SmwBubblePlayer(p, false);
  }
}

static void SmwStepExtraPlayer(int p) {
  CoopPlayer *cp = &g_coop[p];
  // Where they stand on a tilting platform. In the campaign it is kept in their RAM image, outside the swapped bytes.
  uint16 *tilt = g_ow.active ? g_ow.tilt[p] : &CTX16(p, player_on_tilting_platform_xpos);
  SmwPlayerCtxLoad(p);

  // Same derivation as PollJoypadInputs. Start, Select and L/R belong to the first player.
  uint16 pad = CTX8(0, player_current_state) == 11 ? 0 : RtlLocalPlayerInput(p);  // 11: the princess is saved.
  uint8 hold1 = SmwReverseBits(pad) & 0xCF, hold2 = SmwReverseBits(pad >> 8) & (g_ow.active ? 0xF0 : 0xC0);
  uint8 press1 = hold1 & ~cp->prev_hold1, press2 = hold2 & ~cp->prev_hold2;
  cp->prev_hold1 = hold1;
  cp->prev_hold2 = hold2;
  io_controller_hold1 = hold1 | (hold2 & OwMergeMask(0xC0));
  io_controller_hold2 = hold2;
  io_controller_press1 = press1 | (press2 & OwMergeMask(0x40));
  io_controller_press2 = press2;
  if (g_ow.active)
    OwPlayerInput(p);
  if (player_current_state) {
    io_controller_hold1 &= ~4;
    io_controller_press1 &= ~0x40;
    io_controller_press2 &= ~0x40;
  }
  if (cp->thrown) {
    io_controller_hold1 = 4;  // Tumbling: stays ducked.
    io_controller_hold2 = io_controller_press1 = io_controller_press2 = 0;
  }

  uint8 mode = misc_game_mode, sublevels = counter_sublevels_entered, exit_action = misc_exit_level_action;
  bool switch_down = misc_color_of_palace_switch_pressed1;
  uint8 end_timer = timer_end_level, music = io_music_ch1, music_backup = misc_music_register_backup;
  if (!flag_sprites_locked)
    for (uint8 *timer = &player_anim_timer; timer <= &timer_active_cape_spin; ++timer)
      if (*timer)
        --*timer;
  player_hide_player_tile_flags = 0;
  UpdateCurrentPlayerPositionRAM();
  SmwUpdatePlayerOnScreenPos();
  uint16 tilt_x = player_on_tilting_platform_xpos, tilt_y = player_on_tilting_platform_ypos;
  if (g_ow.arena || !g_ow.active)
    player_on_tilting_platform_xpos = tilt[0], player_on_tilting_platform_ypos = tilt[1];
  GameMode14_InLevel_HandlePlayerState();
  if (g_ow.arena || !g_ow.active) {
    tilt[0] = player_on_tilting_platform_xpos, tilt[1] = player_on_tilting_platform_ypos;
    player_on_tilting_platform_xpos = tilt_x, player_on_tilting_platform_ypos = tilt_y;
  }
  if (g_ow.active)
    OwPlayerEdit(p);
  PlayerDraw();  // Collects the tiles, and moves this player's Yoshi along.
  // Pipes and doors are caught where they start. This catches whatever else got through.
  misc_game_mode = mode;
  counter_sublevels_entered = sublevels;
  misc_exit_level_action = exit_action;
  if (switch_down == !!misc_color_of_palace_switch_pressed1) {  // Else they pressed a palace switch, which ends the level.
    timer_end_level = end_timer;
    io_music_ch1 = music;
    misc_music_register_backup = music_backup;
  }
  if (player_current_state == 7 || player_current_state >= 9)
    player_current_state = 0;
  SmwEndExtraPlayer(p);
}

// Normal sprites act on the loaded player. In the co-op room each sprite runs with its target
// player loaded (the carrier, else the nearest), and contact checks may switch to another
// player that touches it. The first player is put back after every sprite.
static bool CoopSpritesActive(void) {
  return g_simultaneous_coop && g_coop[1].active && SmwLocalCoopRoom() && SmwPlayerCtxLoaded() == 0;
}

static void CoopSwapTo(int p) {
  int loaded = SmwPlayerCtxLoaded();
  if (p != loaded) {
    SmwPlayerCtxStore(loaded);
    SmwPlayerCtxLoad(p);
  }
}

static bool CoopCanTouch(int p) {
  return CoopAlive(p) && CTX8(p, player_current_state) == 0;
}

void SmwCoopBeginNormalSprites(void) {
  if (!CoopSpritesActive())
    return;
  for (int p = 1; p < g_simultaneous_players; ++p) {
    if (!CoopAlive(p))
      continue;
    CoopSwapTo(p);
    player_carrying_something_flag1 = player_carrying_something_flag2;
    player_carrying_something_flag2 = 0;
    misc_player_on_solid_sprite = 0;
    flag_player_in_lakitus_cloud = 0;
    yoshi_stray_yoshi_flag = sprites_yoshi_slot_index;
    sprites_yoshi_slot_index = 0;
    UpdateCurrentPlayerPositionRAM();
    SmwUpdatePlayerOnScreenPos();
  }
  CoopSwapTo(0);
}

// The end of ProcessNormalSprites for the others: a player whose Yoshi did not run gets off.
void SmwCoopEndNormalSprites(void) {
  if (!CoopSpritesActive())
    return;
  // A player carrying another holds them as a carried sprite: the carry pose, and no spin jump or shell grab.
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (g_coop[p].carrying && !g_coop[p].in_mouth && !CTX8(p, player_riding_yoshi_flag))
      CTX8(p, player_carrying_something_flag1) = CTX8(p, player_carrying_something_flag2) = 1;
  for (int p = 1; p < g_simultaneous_players; ++p)
    if (CoopAlive(p) && !CTX8(p, sprites_yoshi_slot_index))
      CTX8(p, player_riding_yoshi_flag) = CTX8(p, player_relative_yposition_during_screen_shake) = 0;
}

// A Yoshi mounted by a player other than the one it ran with: that player owns it from now on. The rest of this run
// seats the rider, so it stays with them: a later contact check must not hand the Yoshi to another player.
void SmwCoopYoshiMounted(uint8 k) {
  if (!g_in_sprite)
    return;
  g_bound = true;
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (CTX8(p, sprites_yoshi_slot_index) == k + 1)
      CTX8(p, sprites_yoshi_slot_index) = 0;
  sprites_yoshi_slot_index = k + 1;
}

void SmwCoopGiveSprite(uint8 k, int p) { g_spr_owner[k] = p + 1; }

// Returns false for a sprite that has no player to run with.
bool SmwCoopBeginSprite(uint8 k) {
  if (!CoopSpritesActive())
    return true;
  CoopSyncOwners(0);
  bool yoshi = spr_current_status[k] == 8 && spr_spriteid[k] == 0x35;
  int target = -1, best = 0;
  bool bound = (spr_current_status[k] == 11 || CoopSticky(k)) && g_spr_owner[k] && CoopAlive(g_spr_owner[k] - 1);
  if (bound)
    target = g_spr_owner[k] - 1;
  if (!bound && yoshi && spr_table00c2[k] == 1) {
    // A ridden Yoshi runs with its rider, who claimed its slot when mounting. The game marks the rider as riding
    // only on the next frame, so the claim alone decides.
    for (int p = 0; p < g_simultaneous_players; ++p)
      if (CoopAlive(p) &&
          (CTX8(p, sprites_yoshi_slot_index) == k + 1 || CTX8(p, yoshi_stray_yoshi_flag) == k + 1))
        target = p, bound = true;
  }
  if (target < 0 && g_ow.arena)
    target = OwArenaTarget(k);
  int nearest = -1;
  for (int p = 0; target < 0 && p < g_simultaneous_players; ++p) {
    // A loose Yoshi needs a player without a Yoshi, as it claims the player's slot for drawing.
    if (!CoopAlive(p) || (yoshi && (CTX8(p, player_riding_yoshi_flag) || CTX8(p, sprites_yoshi_slot_index))))
      continue;
    int dx = (int16)(GetSprXPos(k) - CoopX(p) - 8), dy = (int16)(GetSprYPos(k) - CoopY(p) - 16);
    int distance = dx * dx + dy * dy;
    if (nearest < 0 || distance < best)
      nearest = p, best = distance;
  }
  if (target < 0)
    target = nearest;
  if (yoshi && target < 0)
    return false;  // Everyone has a Yoshi already.
  g_in_sprite = true;
  g_cur_sprite = k;
  g_bound = bound || spr_current_status[k] == 11;
  CoopSwapTo(IntMax(target, 0));
  return true;
}

void SmwCoopEndSprite(void) {
  if (!g_in_sprite)
    return;
  g_in_sprite = false;
  int p = SmwPlayerCtxLoaded();
  if (g_cur_sprite >= 0 && CoopSticky(g_cur_sprite) &&
      (!g_spr_owner[g_cur_sprite] || !CoopAlive(g_spr_owner[g_cur_sprite] - 1)))
    g_spr_owner[g_cur_sprite] = p + 1;
  g_cur_sprite = -1;
  if (p) {
    SmwEndExtraPlayer(p);
  } else {
    CoopSyncOwners(0);
    if (timer_end_level)
      g_level_ending = true;
  }
}

static bool CoopTouchesSprite(uint8 k) {
  CollInfo ci;
  if (player_current_state ||
      (uint8)(player_current_xpos - GetSprXPos(k) + 80) >= 0xA0 ||
      (uint8)(player_current_ypos - GetSprYPos(k) + 96) >= 0xC0)
    return false;
  if (!(misc_nmito_use_flag & 0x40) && (spr_table1632[k] ^ player_current_layer_priority))
    return false;
  StandardSpriteToSpriteCollisionChecks_GetMarioClipping(&ci);
  StandardSpriteToSpriteCollisionChecks_GetSpriteClippingA(k, &ci);
  return StandardSpriteToSpriteCollisionChecks_CheckContact(&ci);
}

// Called where the sprite code starts a contact check with the loaded player.
void SmwCoopRetargetForSprite(uint8 k) {
  if (!g_in_sprite || g_no_retarget || g_bound)
    return;
  g_no_retarget = true;
  int home = SmwPlayerCtxLoaded();
  if (!CoopTouchesSprite(k)) {
    for (int p = 0; p < g_simultaneous_players; ++p) {
      if (p == home || !CoopCanTouch(p))
        continue;
      CoopSwapTo(p);
      if (CoopTouchesSprite(k))
        break;
      CoopSwapTo(home);
    }
  }
  g_no_retarget = false;
}

void SmwCoopNoteMarioClip(CollInfo *ci) {
  g_clip_ci = ci;
  g_clip_copy[0] = ci->r0, g_clip_copy[1] = ci->r1, g_clip_copy[2] = ci->r2;
  g_clip_copy[3] = ci->r3, g_clip_copy[4] = ci->r8, g_clip_copy[5] = ci->r9;
}

// A sprite's own contact test against the loaded player found nothing: try the other players.
bool SmwCoopRetryMarioContact(CollInfo *ci) {
  if (!g_in_sprite || g_no_retarget || g_bound || ci != g_clip_ci ||
      g_clip_copy[0] != ci->r0 || g_clip_copy[1] != ci->r1 || g_clip_copy[2] != ci->r2 ||
      g_clip_copy[3] != ci->r3 || g_clip_copy[4] != ci->r8 || g_clip_copy[5] != ci->r9)
    return false;
  g_no_retarget = true;
  int home = SmwPlayerCtxLoaded();
  bool found = false;
  for (int p = 0; p < g_simultaneous_players && !found; ++p) {
    if (p == home || !CoopCanTouch(p))
      continue;
    CoopSwapTo(p);
    StandardSpriteToSpriteCollisionChecks_GetMarioClipping(ci);
    found = StandardSpriteToSpriteCollisionChecks_CheckContact(ci);
    if (!found)
      CoopSwapTo(home);
  }
  if (!found)
    StandardSpriteToSpriteCollisionChecks_GetMarioClipping(ci);
  g_no_retarget = false;
  return found;
}

static int CoopNextPlayer(int prev) {
  static int home;
  if (prev < 0) {
    if (g_no_retarget)
      return -1;
    home = SmwPlayerCtxLoaded();
    g_no_retarget = true;
  } else if (SmwPlayerCtxLoaded() == prev && g_extra_player_died) {
    SmwEndExtraPlayer(prev);  // Hurt by the sprite: settled before the next player is tried.
  }
  for (int p = prev + 1; p < g_simultaneous_players; ++p)
    if (p != home && CoopCanTouch(p)) {
      CoopSwapTo(p);
      return p;
    }
  CoopSwapTo(home);
  g_no_retarget = false;
  return -1;
}

// Loop helper for solid sprites: for (q = SmwCoopNextSolidPlayer(-1); q >= 0; q = SmwCoopNextSolidPlayer(q))
// runs the sprite's solid-contact code once more with each other live player loaded, then restores the original.
int SmwCoopNextSolidPlayer(int prev) {
  return prev < 0 && !g_in_sprite ? -1 : CoopNextPlayer(prev);
}

// The same loop outside of a sprite (the cape), with the first player loaded.
int SmwCoopNextPlayer(int prev) {
  return prev < 0 && !CoopSpritesActive() ? -1 : CoopNextPlayer(prev);
}

void SmwCoopBeginProjectile(void) {
  if (!CoopSpritesActive())
    return;
  g_in_sprite = true;
  g_bound = false;
  g_cur_sprite = -1;
}

void SmwCoopNoteBounce(uint8 k) {
  g_bounce_owner[k] = SmwPlayerCtxLoaded();
}

void SmwCoopBeginBounce(uint8 k) {
  if (CoopSpritesActive() && g_bounce_owner[k] && CoopAlive(g_bounce_owner[k])) {
    CoopSwapTo(g_bounce_owner[k]);
    g_bounce_swapped = true;
  }
}

void SmwCoopEndBounce(void) {
  if (g_bounce_swapped)
    CoopSwapTo(0);
  g_bounce_swapped = false;
}

bool SmwCoopCapturingPlayerTiles(void) {
  return g_capture != NULL;
}

void SmwCoopCaptureTile(uint8 oam_index, uint8 chr, bool large, int x, int y) {
  if (g_capture->tile_count < kCoopMaxTiles)
    g_capture->tiles[g_capture->tile_count++] =
        (CoopTile){x, y, 64 + (oam_index >> 2), chr, get_OamEnt(oam_buf, oam_index)[64].flags, large};
}

// Runs the loaded extra player's PlayerDraw so that its tiles, and those of the Yoshi it draws, are
// collected instead of drawn, then puts back the OAM and tile state that the first player relies on.
void SmwCoopDrawExtraPlayer(void (*draw)(void)) {
  enum { kOam = 0x200, kOamSizes = 0x420, kEntries = 128, kDynamic = 0xD82, kDynamicSize = 0x19 };
  CoopPlayer *cp = &g_coop[SmwPlayerCtxLoaded()];
  uint8 saved_oam[kOamSizes + kEntries - kOam], saved_dynamic[kDynamicSize];
  memcpy(saved_oam, g_ram + kOam, sizeof(saved_oam));
  memcpy(saved_dynamic, g_ram + kDynamic, sizeof(saved_dynamic));
  // Unwritten entries stay below the screen. Off-screen sprites may still set a tile number on theirs.
  for (int e = 0; e < kEntries; ++e)
    g_ram[kOam + e * 4 + 1] = 0xF0;
  cp->tile_count = 0;
  g_capture = cp;
  draw();
  g_capture = NULL;
  // An unset pointer uploads the start of GFX32.
  for (int i = 0; i < 5; ++i) {
    uint16 t = *(uint16 *)&graphics_dynamic_sprite_pointers_top_lo[2 * i];
    cp->gfx_ptr[i] = t ? t : 0x2000;
  }
  cp->gfx_tile7 = graphics_dynamic_sprite_tile7 ? graphics_dynamic_sprite_tile7 : 0x2000;
  // The Yoshi's sprites went to the OAM: take every entry that was written.
  for (int e = 0; e < kEntries; ++e) {
    const uint8 *o = g_ram + kOam + e * 4;
    uint8 size = g_ram[kOamSizes + e];
    if (o[1] >= 0xF0 || cp->tile_count == kCoopMaxTiles)
      continue;
    cp->tiles[cp->tile_count++] = (CoopTile){o[0] - ((size & 1) << 8), o[1], e, o[2], o[3], (size & 2) != 0};
  }
  memcpy(g_ram + kOam, saved_oam, sizeof(saved_oam));
  memcpy(g_ram + kDynamic, saved_dynamic, sizeof(saved_dynamic));
}

// A player held still (the level is ending or the first player died) is only drawn, so it follows the camera.
static void SmwDrawFrozenExtraPlayer(int p) {
  SmwPlayerCtxLoad(p);
  UpdateCurrentPlayerPositionRAM();
  SmwUpdatePlayerOnScreenPos();
  PlayerDraw();
  SmwPlayerCtxStore(p);
  SmwPlayerCtxLoad(0);
}

// Ticket 282: a player who comes down on another's head bounces off it as off an enemy, higher with jump held. It hurts nobody.
static void CoopStepBounce(void) {
  for (int p = 0; p < g_simultaneous_players; ++p) {
    if (!CoopCanTouch(p) || g_coop[p].carried_by || g_coop[p].thrown || (int8)CTX8(p, player_yspeed) <= 0 ||
        !CTX8(p, player_in_air_flag) || CTX8(p, player_climbing_flag) || CTX8(p, player_swimming_flag))
      continue;
    int feet = CoopY(p) + (CTX8(p, player_riding_yoshi_flag) ? 48 : 32);
    for (int q = 0; q < g_simultaneous_players; ++q) {
      if (q == p || !CoopCanTouch(q) || g_coop[q].carried_by || abs(CoopX(p) - CoopX(q)) >= 14)
        continue;
      bool low = CTX8(q, player_ducking_flag) || !CTX8(q, player_current_power_up);
      int head = CoopY(q) + (CTX8(q, player_riding_yoshi_flag) ? low ? 24 : 16 : low ? 16 : 6);
      if (feet < head || feet >= head + 12)  // 12: both at full speed, towards each other.
        continue;
      CTX8(p, player_yspeed) = RtlLocalPlayerInput(p) & 0x101 ? -88 : -48;  // BoostMarioSpeed's.
      io_sound_ch1 = 2;
      int x = CoopX(p), k = 3;
      while (k && smoke_spr_spriteid[k])
        --k;
      if ((uint16)(x - mirror_current_layer1_xpos) < 256) {
        smoke_spr_spriteid[k] = 2;
        smoke_spr_xpos_lo[k] = x;
        smoke_spr_ypos_lo[k] = feet - 12;
        smoke_spr_timer[k] = 8;
      }
      break;
    }
  }
}

void SmwRunExtraPlayers(void) {
  if (!SmwLocalCoopRoom() || !g_coop[1].active)
    return;
  bool frozen = player_current_state == 9 || player_current_state == 12 || timer_end_level || timer_end_level_via_keyhole;
  SmwPlayerCtxStore(0);
  for (int p = 1; p < g_simultaneous_players && misc_game_mode == 0x14; ++p) {
    if (!CoopAlive(p))
      continue;
    if (g_coop[p].carried_by && !frozen) {
      CoopPlaceCarried(p);  // After the carrier's move, where it was done.
      if (g_coop[p].in_mouth)
        g_coop[p].tile_count = 0;
      else
        SmwDrawFrozenExtraPlayer(p);
      continue;
    }
    frozen ? SmwDrawFrozenExtraPlayer(p) : SmwStepExtraPlayer(p);
  }
  if (!frozen)
    CoopStepBounce();
}

// Per axis: when a player leaves or rejoins the group the focus jumps, so the jump is
// kept as an offset (1/16 px) that fades out instead of snapping the camera.
typedef struct CoopFocus {
  int frame, alive, focus, offset;
} CoopFocus;
static CoopFocus g_coop_focus[2] = {{-1}, {-1}};

// Online simultaneous play rolls the game back, and checkpoints carry it: every variable here that lasts from one
// frame to the next. Drawing state (the HUD, the extra rows) is made again each frame.
void SmwSimultaneousSaveLoad(SaveLoadInfo *sli) {
#define X(v) sli->func(sli, &(v), sizeof(v))
#define PER_PLAYER(v) do { \
    if (!g_ow.active) memset(&(v)[4], 0, sizeof(v) / 2); \
    sli->func(sli, (v), g_ow.active ? sizeof(v) : sizeof(v) / 2); \
  } while (0)
  // A zone draws its extra players before switching images. Keep captured
  // tiles and graphics addresses out of both the ring and gameplay hash.
  if (g_ow_zone_blob) {
    for (int p = 0; p < kSmwMaxPlayers; p++)
      sli->func(sli, &g_coop[p], offsetof(CoopPlayer, tile_count));
  } else {
    PER_PLAYER(g_coop);  // The campaign has four players at most: its saved games keep their layout.
  }
  X(g_extra_player_died); X(g_pending_enter); X(g_pending_exit); X(g_level_ending); X(g_timer_seen);
  X(g_fire_owner); X(g_yoshi_thanked); X(g_stuck_frames); X(g_spr_owner); X(g_in_sprite); X(g_no_retarget); X(g_bound);
  X(g_cur_sprite); X(g_bounce_owner); X(g_bounce_swapped); PER_PLAYER(g_reserve); X(g_reserve_sel); X(g_select_owner);
  X(g_select_hold); X(g_select_done); X(g_select_prev); PER_PLAYER(g_carry_prev_pad); PER_PLAYER(g_bubble_prev_pad); X(g_coop_focus);
#undef PER_PLAYER
#undef X
  SmwPlayerCtxSaveLoad(sli);
}

uint16 SmwLocalCoopCameraFocus(uint16 mario, bool vertical) {
  if (!g_coop[1].active || !SmwLocalCoopRoom()) {
    g_coop_focus[vertical].frame = -1;
    return mario;
  }
  int sum = 0, count = 0, leader = INT_MIN, last = INT_MAX, alive = 0;
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (CoopAlive(p)) {
      int v = p == 0 ? (int16)mario : vertical ? CoopY(p) : CoopX(p);
      sum += v;
      leader = IntMax(leader, v);
      last = IntMin(last, v);
      alive |= 1 << p;
      ++count;
    }
  if (!count)
    return mario;
  // Follow the leader so whoever falls behind can drop off-screen and catch up.
  int focus = vertical ? sum / count : g_ow.active && OwArenaScrolls() ? (last + leader) / 2 : IntMax(sum / count, leader - kCoopLeaderLead);
  CoopFocus *f = &g_coop_focus[vertical];
  if (f->frame != snes_frame_counter) {
    if (f->frame < 0)
      f->offset = 0;
    else if (alive != f->alive)
      f->offset += (f->focus - focus) * 16;  // Keep showing where the view was.
    f->offset -= f->offset / 16;
    if (abs(f->offset) < 16)
      f->offset = 0;
    f->frame = snes_frame_counter;
    f->alive = alive;
    f->focus = focus;
  }
  return focus + f->offset / 16;
}

// A block gives its power-up once for every player: copies come up beside sprite j, where there is room.
void SmwCoopExtraPowerUps(uint8 j) {
  uint8 id = spr_spriteid[j];
  if (g_ow.active || !g_coop[1].active || !SmwLocalCoopRoom() || !(id >= 0x74 && id <= 0x77 || id == 0x81))
    return;
  int x = GetSprXPos(j), y = GetSprYPos(j), reach[2] = {0, 0}, k = 11;
  for (int copy = 1; copy < g_simultaneous_players; ++copy) {
    while (k >= 0 && spr_current_status[k])
      --k;
    if (k < 0)
      return;  // shortcut: with all 12 sprite slots in use there are fewer copies.
    int side = copy & 1, to = 0;  // Right first, then left, one block further each time; else the other side.
    for (int i = 0; i < 2 && !to; ++i, side ^= 1) {
      int next = x + (reach[side] + 16) * (side ? 1 : -1);
      if (!CoopSolidAt(next + 8, y - 8))
        reach[side] += 16, to = next - x;
    }
    spr_current_status[k] = spr_current_status[j];
    spr_spriteid[k] = id;
    SetSprXYPos(k, x + to, y);
    InitializeNormalSpriteRAMTables(k);
    ++spr_xoffscreen_flag[k];
    spr_load_status_table_index[k] = 0xff;
    spr_decrementing_table1540[k] = 62;
    spr_yspeed[k] = -48;
    spr_decrementing_table154c[k] = 44;
    if (spr_property_bits190f[k] & 0x80)
      spr_decrementing_table15ac[k] = 16;
  }
}

// A Yoshi block hatches an egg for every other player who has no Yoshi yet.
void SmwCoopExtraYoshiEggs(uint8 j) {
  if (!g_coop[1].active || !SmwLocalCoopRoom())
    return;
  int hitter = SmwPlayerCtxLoaded(), copies = 0;
  for (int p = 0; p < g_simultaneous_players; ++p) {
    if (p == hitter || !CoopAlive(p) || CTX8(p, player_riding_yoshi_flag) ||
        CTX8(p, yoshi_stray_yoshi_flag) || CTX8(p, sprites_yoshi_slot_index))
      continue;
    int k = 11;
    while (k >= 0 && spr_current_status[k])
      --k;
    if (k < 0)
      return;
    ++copies;
    int side = copies & 1 ? 16 : -16;
    spr_current_status[k] = 9;
    spr_spriteid[k] = 0x2c;
    SetSprXYPos(k, GetSprXPos(j) + side * ((copies + 1) / 2), GetSprYPos(j));
    InitializeNormalSpriteRAMTables(k);
    spr_load_status_table_index[k] = 0xff;
    spr_yspeed[k] = -48;
    spr_decrementing_table154c[k] = 44;
    spr_decrementing_table1540[k] = 0;
    spr_table151c[k] = 0x35;
  }
}

// Open world only: the campaign is always drawn at its own size.
static int SmwLocalCoopZoomTargetQ8(void) {
  if (player_current_state == 9 || timer_end_level || CoopAliveCount() < 2 || !SmwCoopCanZoom())
    return 0;
  int min_x = INT_MAX, max_x = INT_MIN, min_y = INT_MAX, max_y = INT_MIN;
  for (int p = 0; p < g_simultaneous_players; ++p)
    if (CoopAlive(p)) {
      min_x = IntMin(min_x, CoopX(p));
      max_x = IntMax(max_x, CoopX(p));
      min_y = IntMin(min_y, CoopY(p));
      max_y = IntMax(max_y, CoopY(p));
    }
  int separation = IntMax(max_x - min_x, (max_y - min_y) * 4 / 3);
  return IntMax(0, IntMin(kLocalCoopZoomRows * 256, (separation - 120) * 256 / 6));
}

// Zoom in 1/256 rows. It eases toward the target once per game frame so the view glides.
int SmwLocalCoopZoomQ8(void) {
  static int zoom, frame = -1;
  if (SmwOwZoomRoom())  // Rows per side that make the view 100 / pct times larger.
    return zoom = kLocalCoopBaseRows * (100 - SmwOwZoomPct()) * 256 / (2 * SmwOwZoomPct());
  if (!g_ow.active || !SmwLocalCoopRoom())
    return zoom = 0;
  if (frame != snes_frame_counter) {
    frame = snes_frame_counter;
    // Zooming back in is gentler, e.g. after someone falls behind into a bubble.
    int target = SmwLocalCoopZoomTargetQ8(), step = (target - zoom) / (target < zoom ? 20 : 12);
    zoom += step ? step : target > zoom ? 1 : target < zoom ? -1 : 0;
  }
  return zoom;
}

// Rows rendered beyond each edge: the zoomed view plus one for filtering.
int SmwLocalCoopZoomRows(void) {
  int zoom = SmwLocalCoopZoomQ8();
  return zoom ? IntMin(kLocalCoopExtraRowsMax, (zoom + 255) / 256 + 1) : 0;
}

static uint32 g_coop_hud[kPpuHudLines][kPpuXPixels];

const uint8 *SmwLocalCoopExtraRow(int y) {
  int index = y < 0 ? y + kLocalCoopExtraRowsMax : y - kLocalCoopBaseRows + kLocalCoopExtraRowsMax;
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

// One scanline of an 8 or 16 pixel wide tile row. flip mirrors it, palette replaces colors 6-15.
static void SmwDrawLocalPlayerTileLine(Ppu *ppu, uint32 *line, int left, int width,
                                       const uint8 *tiles, bool flip, const uint16 *palette,
                                       const uint16 *obj_palette) {
  for (int col = 0; col < width; col++) {
    int x = left + col;
    if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
        ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)
      continue;
    int graphic_x = flip ? width - 1 - col : col;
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

typedef struct CoopPiece {
  int left, top;
  const uint8 *gfx;  // Tile data: a 16x16 piece is two tile rows 16 tiles apart, as in GFX32 and in VRAM.
  bool large, flip;
  uint8 palette;
  bool body;       // The player, not a cape or Yoshi.
  bool character;  // From the character's own tiles: drawn with its full palette.
} CoopPiece;

typedef struct CoopSprite {
  int player;
  int bubble_left, bubble_top;
  bool bubble;
  const uint16 *palette, *character_palette;
  int count;
  CoopPiece pieces[kCoopMaxTiles];
} CoopSprite;

// Toad and Toadette, from coop_characters.dat (built by assets/coop_characters.py): their tiles over a copy of GFX32,
// and their player palette (colors 6-15) for the normal and fire power-ups, as the game keeps Mario's and Luigi's.
// Without the file players 3 and 4 are recolored and alternating play stays with Mario and Luigi.
typedef struct CoopCharacter {
  uint8 *gfx;
  uint16 palette[2][10];
  uint8 own[0x8000 / 32];  // By 8x8 tile of the copy: drawn by the sheet (the cape and the rest stay the game's).
} CoopCharacter;
static CoopCharacter g_coop_characters[3];  // Toad, Toadette, and yellow Toad (Toad recolored).

// Yellow Toad: blue Toad with his blues turned to yellows and golds; light blues become pale yellow.
static uint16 YellowFromBlue(uint16 c) {
  int r = c & 31, g = c >> 5 & 31, b = c >> 10 & 31;
  if (b <= r + 4)
    return c;
  return b | (r < 16 ? b * 4 / 5 : g) << 5 | (r * 3 / 5) << 10;
}

// Changes a 4bpp 8x8 tile's colors through map (color -> color).
static void RecolorTile(uint8 *tile, const uint8 map[16]) {
  for (int y = 0; y < 8; ++y)
    for (int x = 0; x < 8; ++x) {
      int b = 7 - x;
      uint8 *p = tile + y * 2;
      int ink = (p[0] >> b & 1) | (p[1] >> b & 1) << 1 | (p[16] >> b & 1) << 2 | (p[17] >> b & 1) << 3, to = map[ink];
      p[0] = (p[0] & ~(1 << b)) | (to & 1) << b;
      p[1] = (p[1] & ~(1 << b)) | (to >> 1 & 1) << b;
      p[16] = (p[16] & ~(1 << b)) | (to >> 2 & 1) << b;
      p[17] = (p[17] & ~(1 << b)) | (to >> 3 & 1) << b;
    }
}

static int ColorDistance(uint16 a, uint16 b) {
  int dr = (a & 31) - (b & 31), dg = (a >> 5 & 31) - (b >> 5 & 31), db = (a >> 10 & 31) - (b >> 10 & 31);
  return dr * dr + dg * dg + db * db;
}

// The cape is the game's own tiles, which Mario's palette colors yellow (15), orange (14) and dark red (8); a
// character's palette has other colors there. Its copy of the cape is redrawn with a yellow from its normal palette
// (the cape is never worn with fire), freeing a color the normal palette has twice if there is no yellow, and the
// game's fixed orange (4) and brown (3). Then the cape counts as the character's own tiles.
static void CoopYellowCape(CoopCharacter *ch) {
  // The cape's 16x16 tiles (kPlayerGFXRt_CapeTilePointerIndex, kPlayerGFXRt_DATA_00E1D4) and 8x8 ones (00E1D4).
  static const uint8 kCape16[] = {0x0a, 0x22, 0x2c, 0x40, 0x42, 0x44, 0x6e, 0x84, 0x86, 0x88, 0x8a,
                                  0x8c, 0x8e, 0x92, 0xa4, 0xa6, 0xac, 0xae, 0xca, 0xcc, 0xeb, 0xed};
  static const uint8 kCape8[] = {0x00, 0x01, 0x03, 0x06, 0x80, 0x81, 0x82, 0x84, 0x86, 0x90, 0x91, 0xce};
  uint16 *normal = ch->palette[0];
  int yellow = -1;
  for (int i = 0; i < 10; ++i)
    if ((normal[i] & 31) >= 24 && (normal[i] >> 5 & 31) >= 24 && (normal[i] >> 10 & 31) < 16)
      yellow = i;
  if (yellow < 0) {
    // The twin whose fire color is nearest takes its pixels.
    int best = INT_MAX, from = -1, to = -1;
    for (int i = 0; i < 10; ++i)
      for (int j = i + 1; j < 10; ++j)
        if (normal[i] == normal[j] && ColorDistance(ch->palette[1][i], ch->palette[1][j]) < best)
          best = ColorDistance(ch->palette[1][i], ch->palette[1][j]), from = j, to = i;
    if (from < 0)
      return;
    uint8 merge[16];
    for (int k = 0; k < 16; ++k)
      merge[k] = k == from + 6 ? to + 6 : k;
    for (int t = 0; t < kGfx32_SIZE / 32; ++t)
      if (ch->own[t])
        RecolorTile(ch->gfx + 32 * t, merge);
    normal[from] = 31 | 31 << 5;
    yellow = from;
  }
  uint8 cape[16];
  for (int k = 0; k < 16; ++k)
    cape[k] = k == 15 ? yellow + 6 : k == 14 ? 4 : k == 8 ? 3 : k;
  for (int i = 0; i < (int)(sizeof(kCape16) + sizeof(kCape8)); ++i) {
    int t = i < (int)sizeof(kCape16) ? kCape16[i] : kCape8[i - sizeof(kCape16)];
    for (int k = 0; k < (i < (int)sizeof(kCape16) ? 4 : 1); ++k) {
      int tile = t + (k & 1) + (k >> 1) * 16;  // A 16x16 tile's second row is 16 tiles on.
      if (!ch->own[tile] && 32 * tile + 32 <= kGfx32_SIZE) {
        RecolorTile(ch->gfx + 32 * tile, cape);
        ch->own[tile] = 1;
      }
    }
  }
}

void SmwLoadCoopCharacters(void) {
  static const char *const kFiles[] = {"coop_characters.dat", "assets/coop_characters.dat"};
  size_t length = 0;
  uint8 *data = NULL;
  for (int i = 0; i < 2 && !data; ++i)
    data = ReadWholeFile(kFiles[i], &length);
  if (!data)
    return;
  size_t pos = 16;
  if (length < pos || memcmp(data, "SMWCOOPC", 8) || *(uint32 *)(data + 8) != 2 || *(uint32 *)(data + 12) != 2)
    goto bad;
  for (int c = 0; c < 2; ++c) {
    CoopCharacter *ch = &g_coop_characters[c];
    if (pos + 44 > length)
      goto bad;
    memcpy(ch->palette, data + pos, 40);
    uint32 tiles = *(uint32 *)(data + pos + 40);
    pos += 44;
    ch->gfx = malloc(kGfx32_SIZE);
    memcpy(ch->gfx, kGfx32, kGfx32_SIZE);
    for (uint32 i = 0; i < tiles; ++i, pos += 130) {
      uint16 offset = pos + 130 <= length ? *(uint16 *)(data + pos) : 0xffff;
      if (offset + 0x200 + 64 > kGfx32_SIZE)
        goto bad;
      memcpy(ch->gfx + offset, data + pos + 2, 64);
      memcpy(ch->gfx + offset + 0x200, data + pos + 66, 64);
      for (int t = 0; t < 2; ++t)
        ch->own[(offset >> 5) + t] = ch->own[((offset + 0x200) >> 5) + t] = 1;
    }
  }
  free(data);
  for (int c = 0; c < 2; ++c)
    CoopYellowCape(&g_coop_characters[c]);
  g_coop_characters[2] = g_coop_characters[0];  // Shares Toad's tiles.
  for (int f = 0; f < 2; ++f)
    for (int i = 0; i < 10; ++i)
      g_coop_characters[2].palette[f][i] = YellowFromBlue(g_coop_characters[0].palette[f][i]);
  return;
bad:
  fprintf(stderr, "Ignoring coop_characters.dat: it is not a valid file.\n");
  for (int c = 0; c < 2; ++c) {
    free(g_coop_characters[c].gfx);
    g_coop_characters[c].gfx = NULL;
  }
  free(data);
}

static const CoopCharacter *CoopCharacterOf(int c) {
  return c >= 2 && c <= 4 && g_coop_characters[c - 2].gfx ? &g_coop_characters[c - 2] : NULL;
}

static const CoopCharacter *CoopPlayerCharacter(int p) {
  return CoopCharacterOf(SmwCharacterOfPlayer(OwZonePlayer(p)));
}

// `from` is a palette of `character` that stays where it is; made once for each color.
static const uint16 *Recolored(const uint16 *from, int character, bool fire, int color) {
  static struct { const uint16 *from; uint16 made[10]; } cache[2 * (kLookCharacters + 2)][kLookColors];
  if (!color) return from;
  for (int i = 0; i < countof(cache); i++) {
    if (!cache[i][color].from) {
      cache[i][color].from = from;
      OwLookRecolor(cache[i][color].made, from, character, fire, color);
    }
    if (cache[i][color].from == from) return cache[i][color].made;
  }
  return from;
}

const uint16 *SmwLookPalette(int character, int color, bool fire) {
  // Without the Toads' graphics they are drawn as Mario and Luigi.
  return Recolored(SmwCharacterPalette(character, fire), CoopCharacterOf(character) ? character : character & 1, fire, color);
}

static int ColorOfPlayer(int p) {
  return g_ow.active ? OwLookColor(g_ow.look[OwZonePlayer(p)]) : 0;
}

// The palette for a player's tiles that are not their character's own: Mario's or Luigi's, or a recolored Mario for
// the Toads and Toadette (and players 3 and 4 without coop_characters.dat).
static const uint16 *CoopStockPalette(int p, uint8 power) {
  int c = SmwCharacterOfPlayer(OwZonePlayer(p));
  const uint16 *stock = c < 2 ? kPlayerPalettes + c * 10 + (power == 3 ? 20 : 0) : c >= kCharacterRecolored ? SmwCharacterPalette(c, power == 3) : kCoopExtraPalettes[c == 2 ? 0 : 1];
  return Recolored(stock, 0, c < 2 && power == 3, ColorOfPlayer(p));
}

bool SmwHasCharacter(int character) {
  return character < 2 || CoopCharacterOf(character);
}

// Ticket 247: players 6-8 of a full game are Luigi with his greens turned to another color.
static const uint16 *RecoloredPalette(int which, bool fire) {
  static uint16 made[3][2][10];
  uint16 *out = made[which][fire];
  for (int i = 0; i < 10; ++i) {
    uint16 from = kPlayerPalettes[10 + (fire ? 20 : 0) + i];
    int r = from & 31, g = from >> 5 & 31, b = from >> 10 & 31;
    if (g > r + 2 && g > b + 2)
      from = which == 0 ? r / 2 | g << 5 | g << 10 : which == 1 ? g * 3 / 4 | r / 2 << 5 | g << 10 : g | g << 5 | g << 10;
    out[i] = from;
  }
  return out;
}

// Character 0-7 (Mario, Luigi, Toad, Toadette, yellow Toad, then the recolored ones): player graphics in GFX32's layout, and colors 6-15 of its
// palette.
const uint8 *SmwCharacterGfx(int character) {
  const CoopCharacter *ch = CoopCharacterOf(character);
  return ch ? ch->gfx : kGfx32;
}

const uint16 *SmwCharacterPalette(int character, bool fire) {
  const CoopCharacter *ch = CoopCharacterOf(character);
  if (character >= kCharacterRecolored) return RecoloredPalette((character - kCharacterRecolored) % 3, fire);
  return ch ? ch->palette[fire] : kPlayerPalettes + (character & 1) * 10 + (fire ? 20 : 0);
}

// The player graphics GFX32 for player p: their character's tiles, or the game's own.
static const uint8 *CoopGfx32(int p) {
  const CoopCharacter *ch = CoopPlayerCharacter(p);
  return ch ? ch->gfx : kGfx32;
}

// Whether a piece's graphics are the character's own tiles, which use its palette.
static bool CoopCharacterTile(int p, const uint8 *gfx) {
  const CoopCharacter *ch = CoopPlayerCharacter(p);
  return ch && gfx >= ch->gfx && gfx < ch->gfx + kGfx32_SIZE && ch->own[(gfx - ch->gfx) >> 5];
}

static const uint16 *CoopCharacterPalette(int p, uint8 power) {
  const CoopCharacter *ch = CoopPlayerCharacter(p);
  return ch ? SmwPlayerPalette(OwZonePlayer(p), power == 3) : NULL;
}

static const uint8 *SmwCoopTileGfx(const CoopPlayer *cp, const CoopTile *t) {
  unsigned ram;
  if (t->large && t->chr <= 8 && !(t->chr & 1))
    ram = cp->gfx_ptr[t->chr >> 1];
  else if (t->chr == 0x7f)
    ram = cp->gfx_tile7;
  else {
    // Everything else is a fixed tile in the sprite pages of VRAM.
    unsigned base = t->flags & 1 ? PPU_objTileAdr2(g_ppu) : PPU_objTileAdr1(g_ppu);
    return (const uint8 *)(g_ppu->vram + ((base + (t->chr >> 4) * 0x100 + (t->chr & 15) * 16) & 0x7fff));
  }
  // The dynamic tiles are uploaded from RAM; a 16x16 one is followed by its second row 0x200 bytes on. GFX32 is copied
  // to RAM at 0x2000, as the first player's character: the others' come from their own copy.
  if (ram >= 0x2000 && ram + 0x240 <= 0x2000 + kGfx32_SIZE)
    return CoopGfx32(cp - g_coop) + ram - 0x2000;
  return ram + 0x240 <= 0x20000 ? g_ram + ram : NULL;
}

static int SmwPrepareCoopSprites(CoopSprite *out) {
  int count = 0;
  // The level-end and keyhole iris would not clip these.
  if (timer_end_level_via_keyhole || timer_hdmawindow_scaling_factor)
    return 0;
  for (int p = 0; p < g_simultaneous_players; ++p) {
    // The native player draws itself.
    if (p == 0 ? !g_coop[0].bubbled : !g_coop[p].active)
      continue;
    const CoopPlayer *cp = &g_coop[p];
    CoopSprite *s = &out[count];
    uint8 power = cp->bubbled ? 0 : CTX8(p, player_current_power_up);
    s->player = p;
    s->bubble = cp->bubbled;
    s->count = 0;
    s->palette = CoopStockPalette(p, power);
    s->character_palette = CoopCharacterPalette(p, power);
    if (cp->bubbled) {
      // Small player's P-Balloon pose inside the bubble.
      unsigned gfx[2] = {kPlayerGFXRt_HeadTilePointerIndex[66], kPlayerGFXRt_BodyTilePointerIndex[66]};
      int left = (cp->bubble_x >> 4) - mirror_current_layer1_xpos;
      int top = (cp->bubble_feet >> 4) - 32 - mirror_current_layer1_ypos;
      s->bubble_left = left - 8;
      s->bubble_top = top - 2;
      for (int i = 0; i < 2; ++i) {
        unsigned offset = ((gfx[i] & 0xf7) << 6) + ((gfx[i] & 8) ? 0x4000 : 0);
        s->pieces[i] = (CoopPiece){left, top - 6 + 16 * i, CoopGfx32(p) + offset, true, true, 0, true,
                                   CoopCharacterTile(p, CoopGfx32(p) + offset)};
      }
      s->count = 2;
    } else {
      // Back to front: a lower OAM index is drawn on top.
      CoopTile tiles[kCoopMaxTiles];
      memcpy(tiles, cp->tiles, sizeof(tiles));
      for (int i = 1; i < cp->tile_count; ++i)
        for (int j = i; j > 0 && tiles[j].order > tiles[j - 1].order; --j) {
          CoopTile t = tiles[j];
          tiles[j] = tiles[j - 1];
          tiles[j - 1] = t;
        }
      for (int i = 0; i < cp->tile_count; ++i) {
        const uint8 *gfx = SmwCoopTileGfx(cp, &tiles[i]);
        bool character = gfx && CoopCharacterTile(p, gfx);
        if (gfx)
          s->pieces[s->count++] = (CoopPiece){tiles[i].x, tiles[i].y, gfx, tiles[i].large,
                                              (tiles[i].flags & 0x40) != 0, (tiles[i].flags >> 1) & 7,
                                              !(tiles[i].flags & 15) && (tiles[i].chr == 0 || tiles[i].chr == 2 || tiles[i].chr == 0x7f),
                                              character};
      }
    }
    ++count;
  }
  return count;
}

// Ticket 173: helm and vest, over the players as they are drawn this frame. Only a picture.
typedef struct ArmorLook {
  int player, left, top;
  bool native;
  OwArmorPic pic;
} ArmorLook;
static ArmorLook g_armor_looks[kSmwMaxPlayers];
static int g_armor_count;

enum { kArmorOther = 16 };  // Ink of what is in front of him: his cape, his Yoshi.

static void ArmorInk(ArmorLook *a, int left, int top, const uint8 *gfx, bool large, bool flip, bool body) {
  int size = large ? 16 : 8;
  for (int row = 0; row < size; row++) {
    const uint8 *tiles = gfx + (row & 8 ? 16 * 32 : 0) + (row & 7) * 2;
    for (int col = 0; col < size; col++) {
      int x = left + col - a->left, y = top + row - a->top, from = flip ? size - 1 - col : col, shift = 7 - (from & 7);
      if ((unsigned)x >= kArmorSize || (unsigned)y >= kArmorSize)
        continue;
      const uint8 *p = tiles + (from >> 3) * 32;
      int ink = (p[0] >> shift & 1) | (p[1] >> shift & 1) << 1 | (p[16] >> shift & 1) << 2 | (p[17] >> shift & 1) << 3;
      if (ink)
        a->pic.ink[y][x] = body ? ink : kArmorOther;
    }
  }
}

// Player p's helm and vest over what is in a->pic.ink. palette: colors 6-15, or NULL for all from the PPU's row.
static void ArmorDress(ArmorLook *a, int p, const uint16 *palette) {
  int c = a->native ? SmwPlayerCharacter() : SmwCharacterOfPlayer(OwZonePlayer(p));  // Alone, the native player is Mario.
  const OwInv *v = &g_ow.inv[p];
  if (!CoopCharacterOf(c)) c = 0;
  uint32 colors[16];
  for (int i = 0; i < 16; i++) {
    uint32 bgr = palette && i >= 6 ? palette[i - 6] : g_ppu->cgram[0x80 + i];
    colors[i] = (bgr & 31) << 19 | (bgr >> 5 & 31) << 11 | (bgr >> 10 & 31) << 3;
  }
  bool big = CTX8(p, player_current_power_up) && !g_coop[p].bubbled;
  a->pic.extra = g_ow.extra[OwZonePlayer(p)];
  a->pic.pose = CTX8(p, player_current_pose);
  a->pic.right = CTX8(p, player_facing_direction) != 0;
  OwArmorDress(&a->pic, c == 3 ? kArmorToadette : c >= 2 ? kArmorToad : kArmorMario, big, v->helm ? v->helm - 75 : 0,
               v->vest ? v->vest - 80 : 0, colors, OwLookRgb(ColorOfPlayer(p)));
  a->player = p;
  g_armor_count++;
}

static void SmwPrepareArmor(const CoopSprite *sprites, int count) {
  g_armor_count = 0;
  if (g_ppu_skip_draw || !g_ow.active || misc_game_mode != 20)
    return;
  if ((g_ow.inv[0].helm || g_ow.inv[0].vest || g_ow.extra[OwZonePlayer(0)]) && !g_coop[0].bubbled) {
    // The native player, from the PPU's own sprite list: its dynamic tiles in palette row 0.
    const Ppu *ppu = g_ppu;
    ArmorLook *a = &g_armor_looks[g_armor_count];
    bool found = false;
    memset(a->pic.ink, 0, sizeof(a->pic.ink));
    a->native = true;
    for (int e = 127; e >= 0; e--) {
      int attr = ppu->oam[e * 2 + 1], chr = attr & 0xff, y = ppu->oam[e * 2] >> 8, high = ppu->highOam[e >> 2] >> (e & 3) * 2 & 3;
      if ((attr & 0xf00) || (chr != 0 && chr != 2 && chr != 0x7f))
        continue;
      int x = (ppu->oam[e * 2] & 0xff) - (high & 1) * 256, wide_x = ppu->wideSpriteX[e], wide_y = ppu->wideSpriteY[e];
      if (wide_x != INT16_MAX && (uint8)wide_x == (uint8)x && ((unsigned)wide_x >= kPpuXPixels) == (high & 1))
        x = wide_x;
      if (wide_y != INT16_MAX && (uint8)wide_y == y)
        y = wide_y;
      else if (y >= 0xf0)
        continue;
      if (!found)
        a->left = x - 24, a->top = y - 32;
      found = true;
      ArmorInk(a, x, y, (const uint8 *)(ppu->vram + ((PPU_objTileAdr1(ppu) + chr * 16) & 0x7fff)), high >> 1, attr >> 14 & 1, true);
    }
    if (found)
      ArmorDress(a, 0, NULL);
  }
  for (int i = 0; i < count; i++) {
    const CoopSprite *s = &sprites[i];
    if (!g_ow.inv[s->player].helm && !g_ow.inv[s->player].vest && !g_ow.extra[OwZonePlayer(s->player)])
      continue;
    ArmorLook *a = &g_armor_looks[g_armor_count];
    bool found = false;
    memset(a->pic.ink, 0, sizeof(a->pic.ink));
    a->native = false;
    for (int j = 0; j < s->count && !found; j++)
      if (s->pieces[j].body)
        a->left = s->pieces[j].left - 24, a->top = s->pieces[j].top - 32, found = true;
    for (int j = 0; j < s->count; j++) {
      const CoopPiece *pc = &s->pieces[j];
      ArmorInk(a, pc->left, pc->top, pc->gfx, pc->large, pc->flip, pc->body);
    }
    if (found)
      ArmorDress(a, s->player, s->character_palette ? s->character_palette : s->palette);
  }
}

enum { kArmorBody = 1, kArmorCrest = 2 };

static void SmwDrawArmorLine(const Ppu *ppu, uint32 *line, int y, const ArmorLook *a, int parts) {
  int row = y - a->top;
  if ((unsigned)row >= kArmorSize)
    return;
  for (int c = 0; c < kArmorSize; c++) {
    uint32 rgb = a->pic.rgb[row][c];
    int x = a->left + c;
    if (!rgb || x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight)
      continue;
    // The native player's own pixels show only where the PPU drew them; his crest goes where any actor would.
    uint16 shown = ppu->bgBuffers[0].data[x + kPpuExtraLeftRight];
    int ink = a->pic.ink[row][c];
    if (!(parts & (ink ? kArmorBody : kArmorCrest)))
      continue;
    if (a->native && ink ? (shown & 0xff) != 0x80 + ink : shown >= 0xa000)
      continue;
    line[x] = ppu->brightnessMult[rgb >> 19 & 31] << 16 | ppu->brightnessMult[rgb >> 11 & 31] << 8 | ppu->brightnessMult[rgb >> 3 & 31];
  }
}

// Render-only village actors, anchored to the floor below row 31.
static void SmwDrawTownLine(Ppu *ppu, uint32 *line, int y) {
  const OwTown *town = &g_ow.town;
  if (!town->count) return;
  for (int i = 0; i < town->count; i++) {
    const OwNpc *a = &town->actors[i];
    int row = y + mirror_current_layer1_ypos - (a->floor - g_ow.window_y0) * 16 + 32;
    if (a->graves) row = y + mirror_current_layer1_ypos - (OwFolkDoorFloor(a) - g_ow.window_y0) * 16 + 32;
    else if (row < 0 || row >= 48) continue;
    int origin = (town->left - g_ow.window_x0) * 16 - mirror_current_layer1_xpos;
    if (a->graves && row >= 20 && row < 32) {  // Ticket 160: a stone by the door for whoever lived here.
      static const uint16 stone[12] = {0x078, 0x0fc, 0x1fe, 0x1fe, 0x1fe, 0x1fe, 0x1fe, 0x1fe, 0x1fe, 0x1fe, 0x3ff, 0x3ff};
      static const uint16 light[12] = {0, 0x030, 0x030, 0x0fc, 0x0fc, 0x030, 0x030, 0x030, 0x030, 0, 0, 0x155};
      for (int c = 0; c < 10; c++) {
        int x = origin + a->door - 13 + c;
        if (!(stone[row - 20] >> c & 1) || x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
            ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)
          continue;
        int v = light[row - 20] >> c & 1 ? 26 : 15;
        line[x] = ppu->brightnessMult[v] << 16 | ppu->brightnessMult[v] << 8 | ppu->brightnessMult[v + 2];
      }
    }
    if (a->state == kNpcInside || a->state == kNpcGone) continue;
    row = y + mirror_current_layer1_ypos - OwFolkFloor(a) + 32;
    if ((unsigned)row >= 32) continue;
    int left = origin + a->x;
    OwVillagerLook look = OwVillagerAppearance(town, i);
    unsigned step = a->x / 4;
    if (a->facing_left) step = 0u - step;
    int frame = a->state == kNpcIdle ? ((g_ow.clock / 36 + i) & 1) : 2 + (step & 3);
    for (int p = 0; p < kOwPlayers; p++) {
      const OwTalk *talk = &g_ow.dialogue.player[p];
      if (talk->line && talk->npc == a->id)
        frame = 6 + ((g_ow.clock / 8) & 1);
    }
    if (a->state == kNpcScared) frame = 8 + ((g_ow.clock / 6) & 1);
    if (a->state == kNpcHurt) frame = 10;
    if (a->state == kNpcRaise || a->state == kNpcStrike) frame = 11 + (a->state == kNpcStrike);
    const uint8 *pixels = kVillagerRow[kVillagerFrame[look.design][frame][row]];
    for (int c = 0; c < 16; c++) {
      int x = left + c;
      if (x < -ppu->extraLeftRight || x >= kPpuXPixels + ppu->extraLeftRight ||
          ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >= 0xa000)
        continue;
      unsigned index = pixels[a->facing_left ? 15 - c : c];
      if (!index) continue;
      uint32 rgb = OwVillagerColor(look, index);
      line[x] = ppu->brightnessMult[rgb >> 19] << 16 |
                ppu->brightnessMult[(rgb >> 11) & 31] << 8 |
                ppu->brightnessMult[(rgb >> 3) & 31];
    }
  }
}

static void SmwDrawCoopActorsLine(Ppu *ppu, int y, uint8 *dest, const CoopSprite *sprites, int count) {
  if (!ppu->renderBuffer || PPU_forcedBlank(ppu))
    return;
  uint32 *line = (uint32 *)dest + ppu->renderOrigin;
  int armor = g_armor_count && g_armor_looks[0].native;
  if (armor) SmwDrawArmorLine(ppu, line, y, &g_armor_looks[0], kArmorBody);
  if (g_ow.active) SmwDrawTownLine(ppu, line, y);
  if (g_ow.active) OwBossDrawLine(ppu, line, y);
  if (g_ow.active) OwYoshiDrawLine(ppu, line, y);
  if (armor) SmwDrawArmorLine(ppu, line, y, &g_armor_looks[0], kArmorCrest);  // The rooms' own walls go where the PPU drew nothing.
  for (int i = 0; i < count; ++i) {
    const CoopSprite *s = &sprites[i];
    if (s->bubble)
      SmwDrawLocalRescueBubble(ppu, line, s->bubble_left, y - s->bubble_top);
    for (int j = 0; j < s->count; ++j) {
      const CoopPiece *pc = &s->pieces[j];
      int size = pc->large ? 16 : 8, row = y - pc->top;
      if (row < 0 || row >= size)
        continue;
      // GFX32 stores 16 tiles per row. Each 4bpp tile occupies 32 bytes.
      const uint8 *tiles = pc->gfx + ((row & 8) ? 16 * 32 : 0) + (row & 7) * 2;
      // A character's own tiles use its palette. Otherwise the player's palette row (0) is replaced, and any
      // other comes from the PPU.
      if (pc->character)
        SmwDrawLocalPlayerTileLine(ppu, line, pc->left, size, tiles, pc->flip, s->character_palette, ppu->cgram + 0x80);
      else
        SmwDrawLocalPlayerTileLine(ppu, line, pc->left, size, tiles, pc->flip, pc->palette ? NULL : s->palette,
                                   ppu->cgram + 0x80 + pc->palette * 16);
    }
    if (armor < g_armor_count && g_armor_looks[armor].player == s->player) SmwDrawArmorLine(ppu, line, y, &g_armor_looks[armor++], kArmorBody | kArmorCrest);
  }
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
  if (SmwOwZoomRoom()) {  // Rows far above the screen must not wrap round to the bottom of the table.
    int camera_y = (int16)mirror_current_layer1_ypos;
    y = camera_y + ((y - camera_y + 256) & 511) - 256;
  } else {
    y &= 511;
  }
  if (OwWorldOn()) {  // Ticket 104: outside the 27-row window the world shows, drawn from generation plus edits.
    // y is a level-table pixel row (the camera's top is table row 0, whatever world row that is); the table holds
    // rows 0..26 (432 px). Past them, read the world: world row y/16 + window_y0. Above world row 0 OwBeyondTile
    // answers air, so the backdrop shows; below the world no view reaches (the re-base clamps y0).
    if (y < 0 || y >= kOwWindowH * 16) {
      int wx = g_ow.window_x0 + ((world_x >> 4) & (kOwWindowW - 1));
      int wy = (y >> 4) + (int)g_ow.window_y0;
      uint16 block = OwBeyondMap16(wx, wy);
      if (block == kMap16Blank)
        return false;  // Air: the backdrop shows as it does inside the window.
      *tile = Lm_GetMap16RomAddr(block)[((world_x & 8) >> 2) | ((y & 8) >> 3)];
      return true;
    }
  }
  int world_width = misc_screens_in_lvl * 256;
  if (!world_width || y < 0 || y >= 0x1b0)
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
  bool coop_room = SmwLocalCoopRoom() || SmwOwZoomRoom();
  if ((!ppu->extraLeftRight && !coop_room) || !in_level)
    return;

  // Cluster flames are four periodic sprites anchored to the background artwork.
  ppu->wideCandleFlames = !g_lunar_magic && flag_run_cluster_sprites &&
                          cluster_spr_spriteid[0] == 5 && cluster_spr_spriteid[1] == 5 &&
                          cluster_spr_spriteid[2] == 5 && cluster_spr_spriteid[3] == 5;

  int world_width = misc_screens_in_lvl * 256;
  if (SmwCoopCanZoom()) {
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


// The shared co-op HUD, composed over the captured classic status bar: the player heads and the team's lives on the
// left, the four reserve slots in the centre, and the native timer, coins and score on the right with the bonus stars
// above the timer. Lettering, digits and symbols are the status bar's own Layer 3 tiles; heads and items are the
// game's sprites in their palettes.
enum {
  kHudHeadX = 6, kHudHeadPitch = 10, kHudHeadY = 15,
  kHudHeadTile = 112,  // A big head from GFX32 that fits its 16x16 tile, turned to face the lives count.
  kHudSlotsCenter = 116, kHudSlotPitch = 19, kHudSlotY = 13, kHudSlotSize = 18,
  // The native timer, coins and score start at 152 and move right to make room for the slots.
  kHudNativeRightX = 152, kHudRightShift = 6,
  kHudStarX = kHudNativeRightX + kHudRightShift, kHudRow1Y = 6,
};

static uint32 HudRgb(int r, int g, int b, int alpha) {
  const Ppu *ppu = g_ppu;
  return (uint32)alpha << 24 | ppu->brightnessMult[r] << 16 | ppu->brightnessMult[g] << 8 | ppu->brightnessMult[b];
}

static uint32 HudBgr(uint16 c) {
  return HudRgb(c & 31, (c >> 5) & 31, (c >> 10) & 31, 0xff);
}

static void HudPixel(int x, int y, uint32 color) {
  if (x >= 0 && x < kPpuXPixels && y >= 0 && y < kPpuHudLines)
    g_coop_hud[y][x] = color;
}

static void HudRect(int x, int y, int w, int h, uint32 color) {
  for (int j = y; j < y + h; ++j)
    for (int i = x; i < x + w; ++i)
      HudPixel(i, j, color);
}

static uint16 HudTilemap(int col, int row) {
  return g_ppu->vram[(0x5000 + row * 32 + col) & 0x7fff];
}

// One 8x8 status-bar tile: `attr` is a tilemap entry whose palette and flips are used.
static void HudTile(int x, int y, int tile, uint16 attr) {
  const Ppu *ppu = g_ppu;
  const uint16 *rows = ppu->vram + ((PPU_bgTileAdr(ppu, 2) + tile * 8) & 0x7fff);
  int palette = (attr >> 10 & 7) * 4;
  for (int py = 0; py < 8; ++py) {
    uint16 bits = rows[attr & 0x8000 ? 7 - py : py];
    for (int px = 0; px < 8; ++px) {
      int shift = attr & 0x4000 ? px : 7 - px;
      int ink = (bits >> shift & 1) | (bits >> (shift + 8) & 1) << 1;
      if (ink)
        HudPixel(x + px, y + py, HudBgr(ppu->cgram[palette + ink]));
    }
  }
}

// A 16x16 sprite graphic in the 4bpp layout of GFX32 and VRAM: the second tile row is 16 tiles on.
// palette replaces colors 6-15; the rest come from CGRAM at palette_base.
static void HudSprite16(int x, int y, const uint8 *gfx, const uint16 *palette, int palette_base, bool flip, bool dim) {
  for (int py = 0; py < 16; ++py)
    for (int px = 0; px < 16; ++px) {
      int gx = flip ? 15 - px : px;
      const uint8 *planes = gfx + (py >> 3) * 16 * 32 + (gx >> 3) * 32 + (py & 7) * 2;
      int shift = 7 - (gx & 7);
      unsigned ink = ((planes[0] >> shift) & 1) | (((planes[1] >> shift) & 1) << 1) |
                     (((planes[16] >> shift) & 1) << 2) | (((planes[17] >> shift) & 1) << 3);
      if (!ink)
        continue;
      uint16 c = palette && ink >= 6 ? palette[ink - 6] : g_ppu->cgram[palette_base + ink];
      if (dim)  // A bubbled player's head is shaded.
        c = (c >> 1) & 0x3def;
      HudPixel(x + px, y + py, HudBgr(c));
    }
}

static void HudHead(int x, int y, int p) {
  uint8 power = CTX8(p, player_current_power_up);
  const uint16 *palette = p == 0 ? GetPlayerPalette() : CoopStockPalette(p, power);
  unsigned t = kHudHeadTile;
  const uint8 *gfx = CoopGfx32(p) + ((t & 0xf7) << 6) + ((t & 8) ? 0x4000 : 0);
  const uint16 *full = CoopCharacterPalette(p, power);
  HudSprite16(x, y, gfx, full ? full : palette, 0x80, true, g_coop[p].bubbled);
}

// The item box sprite as the native status bar draws it, with its palette and the star's flashing.
static void HudItem(int x, int y, int item) {
  static const uint8 kTile[4] = {0x24, 0x26, 0x48, 0x0e}, kPalette[4] = {4, 5, 0, 2}, kStar[4] = {0, 1, 2, 1};
  if (item < 1 || item > 4)
    return;
  const Ppu *ppu = g_ppu;
  int palette = item == 3 ? kStar[(counter_global_frames >> 1) & 3] : kPalette[item - 1], chr = kTile[item - 1];
  const uint8 *gfx = (const uint8 *)(ppu->vram + ((PPU_objTileAdr1(ppu) + (chr >> 4) * 0x100 + (chr & 15) * 16) & 0x7fff));
  HudSprite16(x, y, gfx, NULL, 0x80 + palette * 16, false, false);
}

static void HudSlot(int x, int y, int item, bool selected) {
  uint32 edge = selected ? HudRgb(31, 26, 4, 0xff) : HudRgb(11, 21, 31, 0xff);
  HudRect(x + 1, y + 1, kHudSlotSize - 2, kHudSlotSize - 2, HudRgb(2, 3, 6, 0xa0));
  HudRect(x + 1, y, kHudSlotSize - 2, 1, edge);
  HudRect(x + 1, y + kHudSlotSize - 1, kHudSlotSize - 2, 1, edge);
  HudRect(x, y + 1, 1, kHudSlotSize - 2, edge);
  HudRect(x + kHudSlotSize - 1, y + 1, 1, kHudSlotSize - 2, edge);
  HudItem(x + 1, y + 1, item);
}

static void SmwDrawCoopHud(void) {
  static uint32 native[kPpuHudLines][kPpuXPixels];
  memcpy(native, g_coop_hud, sizeof(native));
  memset(g_coop_hud, 0, sizeof(g_coop_hud));
  if (g_ow.active) return;  // The field HUD owns the entire strip, including player IDs.
  // The native timer, coins and score.
  for (int y = 0; y < kPpuHudLines; ++y)
    memcpy(&g_coop_hud[y][kHudNativeRightX + kHudRightShift], &native[y][kHudNativeRightX],
           (kPpuXPixels - kHudNativeRightX - kHudRightShift) * 4);
  // The dragon coins move from beside the name to the row above the heads.
  for (int y = 0; y < 8; ++y)
    memcpy(&g_coop_hud[kHudRow1Y + y][kHudHeadX], &native[15 + y][64], 32 * 4);

  // Heads in player order, player 1 in front, then one lives count for the team.
  int n = OwZoneSlots();
  for (int p = n - 1; p >= 0; --p)
    HudHead(kHudHeadX + p * kHudHeadPitch, kHudHeadY, p);
  int x = kHudHeadX + (n - 1) * kHudHeadPitch + 17;
  int lives = g_ow_zones ? OwZoneLives(0) : IntMax(0, IntMin((int8)player_current_life_count + 1, 99));
  // As the classic lives count under the name: x, then the digits, the tens left blank below 10.
  HudTile(x, kHudHeadY + 4, 0x26, HudTilemap(3, 3));
  if (lives >= 10)
    HudTile(x + 8, kHudHeadY + 4, lives / 10, HudTilemap(5, 3));
  HudTile(x + 16, kHudHeadY + 4, lives % 10, HudTilemap(5, 3));

  // Bonus stars above the timer.
  int stars = IntMin(*(&player_mario_bonus_stars + player_current_character), 99);
  uint16 digit = HudTilemap(19, 3);
  HudTile(kHudStarX, kHudRow1Y, HudTilemap(9, 3) & 0x3ff, HudTilemap(9, 3));
  if (stars >= 10)
    HudTile(kHudStarX + 8, kHudRow1Y, stars / 10, digit);
  HudTile(kHudStarX + (stars >= 10 ? 16 : 8), kHudRow1Y, stars % 10, digit);

  // The reserve, one slot per player: frames always, the selection in gold with a chevron above, the hold meter below.
  int slots_x = kHudSlotsCenter - (n * kHudSlotPitch - 1) / 2;
  for (int s = 0; s < n; ++s)
    HudSlot(slots_x + s * kHudSlotPitch, kHudSlotY, g_reserve[s], s == g_reserve_sel);
  if (g_reserve_sel >= 0) {
    int sx = slots_x + g_reserve_sel * kHudSlotPitch, gold = HudRgb(31, 26, 4, 0xff);
    for (int i = 0; i < 3; ++i)
      HudRect(sx + 6 + i, kHudSlotY - 5 + i, 6 - 2 * i, 1, gold);
    if (g_select_owner >= 0 && !g_select_done) {
      int fill = (kHudSlotSize - 2) * g_select_hold / kReserveHoldFrames;
      HudRect(sx + 1, kHudSlotY + kHudSlotSize + 1, kHudSlotSize - 2, 3, HudRgb(2, 3, 6, 0xff));
      HudRect(sx + 1, kHudSlotY + kHudSlotSize + 2, fill, 1, gold);
    }
  }
}

void SmwDrawPpuFrame(void) {
  SmwDrawPpuFrameRows(-1, -1);
}

void SmwDrawPpuFrameRows(int above, int below) {
  if (!OwWorldOn())
    memset(g_ppu->spriteBank, 0, sizeof(g_ppu->spriteBank));
  SmwConfigureWideLayers(g_ppu);
  if (OwRenderConfigure(g_ppu))
    g_ppu->wideForegroundTile = SmwWideForegroundTile;
  SmwAlternatingOverworldPalettes();
  // The status bar and item box stay at their size while the world zooms.
  // From the level's fade-in to its fade-out, so the classic status bar never shows first.
  bool coop_hud = g_simultaneous_coop && g_ppu->drawStatusBar && !SmwCoopBossRoom();
  // The presenter reads the shown zone's HUD and zoom rows after all zones
  // have run. Hidden scanlines must not clear or replace that capture.
  uint32 *shown_hud = g_ppu->hudCapture;
  g_ppu->hudCapture = coop_hud && !g_ow_hidden_draw ? g_coop_hud[0] : NULL;
  g_ppu->hudSpriteIndex = player_current_item_box && !g_ow.active ? (misc_nmito_use_flag & 0x40 ? 0 : 0xe0) / 2 : -1;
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
  CoopSprite coop_sprites[kSmwMaxPlayers];
  int coop_count = !g_ppu_skip_draw && SmwLocalCoopRoom() ? SmwPrepareCoopSprites(coop_sprites) : 0;
  SmwPrepareArmor(coop_sprites, coop_count);
  bool draw_actors = coop_count || g_armor_count || (!g_ppu_skip_draw && g_ow.active && (g_ow.town.count || OwBossDrawn() || g_ow.yoshis.last_id));
  bool biome_files = g_biome_available && misc_game_mode == 8;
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
    // Center five file rows between the logo and copyright without changing the saved tilemap.
    bool files = biome_files && i >= 108 && i < 180;
    if (files) g_ppu->vScroll[2] += kBiomeMenuShift;
    ppu_runLine(g_ppu, i);
    if (files) g_ppu->vScroll[2] -= kBiomeMenuShift;
    if (i && draw_actors && g_ppu->renderBuffer)
      SmwDrawCoopActorsLine(g_ppu, i - 1, g_ppu->renderBuffer + (i - 1) * g_ppu->renderPitch,
                            coop_sprites, coop_count);
    SimpleHdma_DoLine(&hdma_chans[0]);
    SimpleHdma_DoLine(&hdma_chans[1]);
    SimpleHdma_DoLine(&hdma_chans[2]);
    //    dma_doHdma(snes->dma);
    if (i == trigger) {
      SmwVectorIRQ();
      trigger = g_snes->vIrqEnabled ? g_snes->vTimer + 1 : -1;
    }
  }
  if (g_ow_hidden_draw) {
    g_ppu->hudCapture = shown_hud;
    return;
  }
  if (g_ppu->hudCapture)
    SmwDrawCoopHud();
  SmwPlayerSetupDraw();
  SmwAlternatingOverworldDraw();
  SmwAlternatingDraw();
  if (above < 0) above = below = SmwLocalCoopZoomRows();
  assert((unsigned)above <= kLocalCoopExtraRowsMax && (unsigned)below <= kLocalCoopExtraRowsMax);
  if (g_ppu->wideForegroundTile) {
    // A view following one player may extend past just one edge.
    for (int i = -above; i < below; i++) {
      int y = i < 0 ? i : i + kLocalCoopBaseRows;
      uint8 *line = (uint8 *)g_local_coop_extra_rows[i + kLocalCoopExtraRowsMax];
      ppu_drawWorldRow(g_ppu, y, line);
      if (draw_actors)
        SmwDrawCoopActorsLine(g_ppu, y, line, coop_sprites, coop_count);
    }
  }
}

void SmwRunOneFrameOfGame(void) {
  // Keep the last sprite positions and game counters. NMI still handles audio, uploads and menu input.
  if (g_ow.active && misc_game_mode == 20 && OwReading(OwSoloSession())) {
    OwAimLatch();
    waiting_for_vblank = 0;
    SmwVectorNMI();
    return;
  }
  if (g_ppu->extraLeftRight || g_ow.active)
    PpuResetWideSpritePositions(g_ppu);
  if (*(uint16 *)reset_sprites_y_function_in_ram == 0)
    SmwVectorReset();
  if (g_simultaneous_coop) {
    if (!SmwLocalCoopRoom())
      SmwCoopLeaveRoom();
    if (misc_game_mode < 0x0B) {  // A new game starts everyone small again.
      g_yoshi_thanked = false;
      memset(g_reserve, 0, sizeof(g_reserve));
      g_reserve_sel = g_select_owner = -1;
      for (int p = 1; p < g_simultaneous_players; ++p)
        SmwPlayerCtxClear(p);
    }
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

bool SmwAtTitleScreens(void) {
  return misc_game_mode >= 0x07 && misc_game_mode <= 0x09;
}

int SmwLevelPauseState(void) {
  if (misc_game_mode != 0x14 || !(flag_pause & 1))
    return 0;
  // The same test the level's pause code uses before Select exits. Co-op can always leave (SmwCoopLeaveLevel).
  return g_simultaneous_coop && !g_ow.active || (
         ow_level_tile_settings[ow_level_number_lo] & 0x80) && (int8)misc_exit_level_action <= 0 ? 2 : 1;
}

// Spike S2 (docs/open-world/spikes/S2-positions.md): move the co-op state kept outside g_ram by whole screens.
void SmwShiftCoopState(int screens) {
  for (int p = 0; p < kSmwMaxPlayers; ++p) {
    g_coop[p].bubble_x += screens * 256 * kLocalActorScale;
    if (p > 0 && g_coop[p].active) {
      CTX16(p, player_xpos) += screens * 256;
      CTX16(p, player_current_xpos) += screens * 256;
      CTX16(p, player_cape_hitbox_x) += screens * 256;
      CTX16(p, yoshi_xpos) += screens * 256;
    }
  }
  g_coop_focus[0].focus += screens * 256;
}

// Ticket 103 (docs/open-world/spikes/S5-vertical.md): move the co-op state kept outside g_ram by whole rows.
// The Y twin of SmwShiftCoopState; rows * 16 px per row. bubble_feet is in 1/16 px, the rest in px.
void SmwShiftCoopStateY(int rows) {
  int px = rows * 16;
  for (int p = 0; p < kSmwMaxPlayers; ++p) {
    g_coop[p].bubble_feet += px * kLocalActorScale;
    g_coop[p].anchor_feet += px;
    if (p > 0 && g_coop[p].active) {
      CTX16(p, player_ypos) += px;
      CTX16(p, player_current_ypos) += px;
      CTX16(p, player_cape_hitbox_y) += px;
      CTX16(p, yoshi_ypos) += px;
    }
  }
  g_coop_focus[1].focus += px;
}

// Zones: the co-op slots a zone keeps. Slot 0 is the native
// player; the others are active or not. Callers have player 0 loaded.
bool SmwCoopSlotActive(int p) { return p == 0 || g_coop[p].active; }

// These references are one-based, with zero meaning nobody.
static uint8 SwapSlotRef(uint8 ref, int a, int b) {
  return ref == a + 1 ? b + 1 : ref == b + 1 ? a + 1 : ref;
}

void SmwCoopSwapSlots(int a, int b) {
  int loaded = SmwPlayerCtxLoaded();
  SmwPlayerCtxStore(loaded);
  SmwPlayerCtxSwap(a, b);
  SmwPlayerCtxLoad(loaded);
  CoopPlayer t = g_coop[a];
  g_coop[a] = g_coop[b];
  g_coop[b] = t;
  for (int i = 0; i < countof(g_fire_owner); i++)
    g_fire_owner[i] = SwapSlotRef(g_fire_owner[i], a, b);
  for (int i = 0; i < kSmwMaxPlayers; i++) {
    g_coop[i].carrying = SwapSlotRef(g_coop[i].carrying, a, b);
    g_coop[i].carried_by = SwapSlotRef(g_coop[i].carried_by, a, b);
  }
  uint16 pad;
  pad = g_carry_prev_pad[a], g_carry_prev_pad[a] = g_carry_prev_pad[b], g_carry_prev_pad[b] = pad;
  pad = g_bubble_prev_pad[a], g_bubble_prev_pad[a] = g_bubble_prev_pad[b], g_bubble_prev_pad[b] = pad;
  uint8 r = g_reserve[a];
  g_reserve[a] = g_reserve[b], g_reserve[b] = r;
}

// Takes slot p (not 0) out of the zone, and forgets who owned which sprite and block.
void SmwCoopDeactivateSlot(int p) {
  if (g_coop[p].carried_by)
    CoopReleaseCarried(p, kReleaseDrop);
  if (g_coop[p].carrying)
    CoopReleaseCarried(g_coop[p].carrying - 1, kReleaseDrop);
  memset(&g_coop[p], 0, sizeof(g_coop[p]));
  SmwPlayerCtxClear(p);
  g_reserve[p] = 0;
  g_coop[0].bubbled = false;
  g_coop[0].zoned = true;
  memset(g_spr_owner, 0, sizeof(g_spr_owner));
  for (int i = 0; i < countof(g_fire_owner); i++)
    if (g_fire_owner[i] == p + 1)
      g_fire_owner[i] = 0;
  memset(g_bounce_owner, 0, sizeof(g_bounce_owner));
}

void SmwCoopActivateSlot(int p) {
  // Seed the focus at the target player so the next camera step eases
  // from that view when a second player joins a solo zone.
  if (p == 1) {
    g_coop_focus[0] = (CoopFocus){ .frame = snes_frame_counter - 1, .focus = player_xpos, .alive = 1 };
    g_coop_focus[1] = (CoopFocus){ .frame = snes_frame_counter - 1, .focus = player_ypos, .alive = 1 };
  }
  memset(&g_coop[p], 0, sizeof(g_coop[p]));
  g_coop[p].active = true;
}
