// Open-world mode (ticket 004): --open-world SEED boots straight into one level.
//
// The stock boot goes title -> file select -> player select -> overworld map, then
// game mode 11 loads a level (GameMode11_LoadSublevel_0096D5 -> LoadLevel ->
// GameMode12_PrepareLevel -> fade -> mode 20 GameMode14_InLevel). Here we keep that
// level-load path but enter it directly: no title, file select, player select or
// overworld map ever runs. The seed is stored for later tickets; the level is fixed.
//
// One game file is edited (src/smw_00.c): InitAndMainLoop_ProcessGameMode checks
// g_ow_active and runs the boot sequence once before the mode dispatch. Everything
// else lives in this file.
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "assets/smw_assets.h"

// The level we drop into: level 0x01 - the fixed boot level for ticket 004, named by
// number only (the asset name decode was unreliable; see the spike note).
#define kOwBootLevel 0x01

bool g_ow_active;
uint64_t g_ow_seed;

// True until the boot sequence has run (set at the end of OwBoot).
static bool g_ow_boot_done;

void OwBoot(void) {
  if (g_ow_boot_done)
    return;
  g_ow_boot_done = true;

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

// Called every frame from InitAndMainLoop_ProcessGameMode while g_ow_active. The first
// frame runs OwBoot (which leaves misc_game_mode at 18); later frames return at once, so
// the stock mode dispatch runs the level load unchanged.
void OwBootStep(void) {
  if (!g_ow_boot_done)
    OwBoot();
}
