// Open-world mode (ticket 004): --open-world SEED boots straight into one level.
//
// The stock boot goes title -> file select -> player select -> overworld map, then
// game mode 11 loads a level (GameMode11_LoadSublevel_0096D5 -> LoadLevel ->
// GameMode12_PrepareLevel -> fade -> mode 20 GameMode14_InLevel). Here we keep that
// level-load path but enter it directly: no title, file select, player select or
// overworld map ever runs. The seed is stored for later tickets; the level is fixed.
//
// One game file is edited (src/smw_00.c): InitAndMainLoop_ProcessGameMode checks
// g_ow.active and runs the boot sequence once before the mode dispatch. Everything
// else lives in this file.
#include <stdio.h>
#include <stdlib.h>
#include "ow_mode.h"
#include "ow_world.h"
#include "coop.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "assets/smw_assets.h"
#include "snes/saveload.h"
#include "util.h"

// The level we drop into: level 0x01 - the fixed boot level for ticket 004, named by
// number only (the asset name decode was unreliable; see the spike note).
#define kOwBootLevel 0x01

OwState g_ow;

void OwSaveLoad(SaveLoadInfo *sli) {
  // Field by field: no struct padding in the bytes, so snapshots and hashes are stable.
#define X(v) sli->func(sli, &g_ow.v, sizeof(g_ow.v))
  X(seed); X(active); X(booted); X(inv); X(dig_cooldown); X(edit_mode); X(window_x0);
  X(edits.count);
  sli->func(sli, g_ow.edits.e, g_ow.edits.count * sizeof(OwEdit));  // Only the used entries.
#undef X
}

static uint32_t HashField(uint32_t h, const void *data, size_t size) {
  for (size_t i = 0; i < size; i++)
    h = (h ^ ((const uint8_t *)data)[i]) * 16777619u;
  return h;
}

uint32_t OwHash(uint32_t h) {
#define X(v) h = HashField(h, &g_ow.v, sizeof(g_ow.v))
  X(seed); X(active); X(booted); X(inv); X(dig_cooldown); X(edit_mode); X(window_x0); X(edits.count);
  h = HashField(h, g_ow.edits.e, g_ow.edits.count * sizeof(OwEdit));
#undef X
  return h;
}

// SMW_OW_SELFCHECK=1 (replaces ticket 006's one-shot snapshot test): every 300 frames save a rollback state,
// let the game run 60 frames while recording the inputs it was fed, load the state, run the same 60 frames again
// with those inputs the way a simultaneous-play rollback does (no sound), and compare the gameplay hashes.
#define kSelfCheckPeriod 300
#define kSelfCheckFrames 60
typedef struct SelfCheckFrame { uint32_t controllers, extra; uint8_t apu_port2; } SelfCheckFrame;

void OwSelfCheckFrame(uint32_t inputs) {
  static int enabled = -1;  // Read the environment once; later frames cost one compare.
  if (enabled < 0)
    enabled = getenv("SMW_OW_SELFCHECK") != NULL && g_ow.active;
  if (!enabled || !g_ow.booted)
    return;
  static ByteArray state;
  static SelfCheckFrame rec[kSelfCheckFrames];
  static int tick, recorded;
  static bool saved;
  if (!saved) {
    if (++tick < kSelfCheckPeriod)
      return;
    tick = recorded = 0;
    RtlSaveRollbackState(&state);
    saved = true;
    return;
  }
  rec[recorded++] = (SelfCheckFrame){ inputs, RtlLocalPlayerInput(2) | (uint32_t)RtlLocalPlayerInput(3) << 12, g_ram[kSmwRam_APUI02] };
  if (recorded < kSelfCheckFrames)
    return;
  uint32_t live = CoopGameplayHash(), counter = snes_frame_counter;
  RtlLoadRollbackState(&state);
  for (int i = 0; i < kSelfCheckFrames; i++) {
    RtlCoopInput in = { rec[i].controllers, rec[i].apu_port2, rec[i].extra, true };
    RtlRunCoopFrame(&in, true);
    g_rtl_game_info->draw_ppu_frame();
  }
  uint32_t again = CoopGameplayHash();
  saved = false;
  if (live != again) {
    printf("ow selfcheck: MISMATCH frame %u (live %08x, replay %08x)\n", (unsigned)counter, live, again);
    fflush(stdout);
    exit(1);
  }
  printf("ow selfcheck: frame %u ok\n", (unsigned)counter);
  fflush(stdout);
}

void OwBoot(void) {
  if (g_ow.booted)
    return;
  g_ow.booted = true;
  // SMW_OW_X0=n starts in the window at world column n (multiple of 16, at most kOwWorldW - kOwWindowW).
  // SMW_OW_GIVE=1: every player starts with 99 dirt in slot 0. Debug, offline only: a joiner does not have the variable.
  if (getenv("SMW_OW_GIVE"))
    for (int p = 0; p < 4; p++)
      g_ow.inv[p].item[0] = kOwDirt, g_ow.inv[p].count[0] = kOwMaxStack;
  if (getenv("SMW_OW_X0"))
    g_ow.window_x0 = (uint16_t)(strtol(getenv("SMW_OW_X0"), NULL, 10) & ~15) % (kOwWorldW - kOwWindowW + 16);

  // Same PPU state as a fresh reset: the game starts from black. This also sets
  // misc_game_mode = 0 and clears the first 8 KB of RAM.
  SmwVectorReset();

  // The same per-new-game state GameMode0A_PlayerSelect_Entry2 sets up: 4 lives, no
  // coins, small Mario, no Yoshi - as if a save file had been played.
  io_music_ch1 = 0x80;
  players_lives[1] = -1;
  uint8 v0 = 0;  // flag_two_player_game == 0: single player.
  do
    players_lives[v0--] = 4;
  while ((v0 & 0x80) == 0);
  player_current_life_count = 4;
  player_current_coin_count = 0;
  yoshi_carry_over_levels_flag = 0;
  player_current_power_up = 0;
  flag_show_continue_and_end = 0;
  *(uint16 *)players_coins = 0;
  *(uint16 *)players_power_up = 0;
  *(uint16 *)players_has_yoshi = 0;
  *(uint16 *)&player_current_item_box = 0;
  *(uint16 *)&player_mario_bonus_stars = 0;
  *(uint16 *)&player_mario_score_lo = 0;
  *(uint16 *)&player_luigi_score_lo = 0;
  player_mario_score_hi = 0;
  player_luigi_score_hi = 0;
  misc_exit_level_action = 0;
  player_current_character = 0;
  SmwAlternatingNewGame();

  // Mario's graphics: the stock boot decompresses GFX32/33 into g_ram+0x2000 at mode 1
  // (Nintendo presents), which we skip. Without it Mario is in OAM but his tiles are blank.
  GraphicsDecompressionRoutines_DecompressGFX32And33();

  // Save-file data the stock path gets from the title's InitializeSaveData and the file
  // select's copy into ow_level_tile_settings. LoadLevel reads ow_level_tile_settings;
  // without it the level's tile settings are garbage.
  InitializeSaveData();
  LoadSaveBufferData();

  // Enter the stock level load at the body of mode 17, GameMode11_LoadSublevel_0096D5,
  // skipping mode 16's loading banner (we never show the map, so no banner needed).
  //
  // Level selection: LoadLevel's counter_sublevels_entered == 0 branch uses
  // misc_intro_level_flag as the level number when it is nonzero (skipping the overworld
  // tile table read, which would otherwise pick the level under the player's map position
  // and clobber ow_level_number_lo), then LmHook_LoadLevelInfo_C returns it unchanged.
  // misc_intro_level_flag = 1 therefore loads level 0x01 directly - no dependence on the
  // overworld tables or the map position. (The stock 0xEB value is a trap: it wraps to
  // 0xEB - 0x24 = 199, the title-demo level, not a world level; and 0 would read the
  // overworld tile table. See the spike note.)
  //
  // flag_show_player_start = 1 does two things: it stops InitializeLevelRAM from running the
  // no-Yoshi pipe cutscene (which would bounce through modes 15-17 again), and it stops
  // LoadLevel from swapping in the generic pipe-entrance screens (kEntranceData) instead of
  // the level's real start position.
  ow_players_map[0] = 0;  // Submap 0; also keeps the tileset table index in range.
  flag_show_player_start = 1;
  misc_intro_level_flag = kOwBootLevel;
  ow_level_number_lo = kOwBootLevel;  // Downstream code (tile settings, exit handling) reads it.
  // Music: with the intro flag set and flag_show_player_start set, HandleSPCUploads_008134
  // and the music tail of 0096D5 both skip the level - so do here what they would have:
  // upload the level music bank and clear the mute the player-select state left in
  // io_music_ch1 (a normal level entry ends with io_music_ch1 = 0).
  HandleSPCUploads_StrtSPCMscUpld(kSpcLevelMusicBank);
  io_music_ch1 = 0;
  // 0096D5 is the body of mode 17 and ends with ++misc_game_mode, so enter it as mode 17
  // (the stock flow gets there by incrementing through the mode table; SmwVectorReset left
  // the mode at 0). 0096D5 then continues into 18 PrepareLevel -> 19 fade -> 20 in-level.
  misc_game_mode = 17;
  GameMode11_LoadSublevel_0096D5();
}

// Called every frame from InitAndMainLoop_ProcessGameMode while g_ow.active. The first
// frame runs OwBoot (which leaves misc_game_mode at 18); later frames return at once, so
// the stock mode dispatch runs the level load unchanged.
void OwBootStep(void) {
  if (!g_ow.booted)
    OwBoot();
}

bool OwXPressed(void) { return (io_controller_press2 & 0x40) != 0; }
bool OwXHeld(void) { return (io_controller_hold2 & 0x40) != 0; }

void OwPlayerInput(int p) {
  OwInv *v = &g_ow.inv[p];
  uint8_t was = v->open, press = io_controller_press1;  // Raw pad, before the mask below: the screen's controls.
  if (v->quiet && !(io_controller_hold1 & 0x80))
    v->quiet = 0;
  OwInvInput(v, (io_controller_hold2 >> 5 & kOwBtnL) | (io_controller_hold2 >> 3 & kOwBtnR));  // L = 0x20, R = 0x10.
  io_controller_hold2 &= ~0x30;  // L/R do nothing else in open-world mode.
  io_controller_press2 &= ~0x30;
  if (v->open && !was)  // Offline: one screen at a time.
    for (int q = 0; q < 4; q++)
      if (q != p && g_ow.inv[q].open)
        v->open = 0;
  if (was && v->open) {  // D-pad right 1, left 2, down 4, up 8; Y 0x40; B 0x80 (A too: the game merges them).
    OwInvCursor(v, (press & 1) - (press >> 1 & 1), (press >> 2 & 1) - (press >> 3 & 1));
    if (press & 0x40)
      OwInvPick(v);
    if (press & 0x80)
      v->open = 0, v->quiet = 1;
  }
  if (was && !v->open)
    OwInvReturnHeld(v);
  if (was || v->open || v->quiet)  // The close frame and the frames until B is up reach the game as no input.
    io_controller_hold1 = io_controller_hold2 = io_controller_press1 = io_controller_press2 = 0;
}
