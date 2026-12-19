# S1 spike — boot straight into a level (ticket 004)

Status: done. Final notes for the implementation in `src/ow_mode.c` (branch `ow/004-boot-level`).

## The path from boot to in-level

- `SmwVectorReset()` (`src/smw_00.c:302`) sets `misc_game_mode = 0` (`g_ram+0x100`), clears the
  first 8 KB of RAM, writes the reset-vector table at `g_ram+0x18000` and zeroes the SPC
  registers. It is what a hard reset runs.
- Every frame `SmwRunOneFrameOfGame` (`src/smw_rtl.c:2001`) runs the game frame, and
  `InitAndMainLoop_ProcessGameMode` (`src/smw_00.c:1021`) dispatches through
  `kInitAndMainLoop_GameModePtrs[misc_game_mode]` (42 entries, `src/smw_00.c:8`).
- Stock boot order: mode 0/1 Nintendo presents → 2 fade → 4 title → 6 circle effect → 7 demo →
  8 file select → 10 player select → `GameMode0A_PlayerSelect_Entry2` (`src/smw_00.c:1969`) which
  sets up lives/coins/character and jumps to `misc_game_mode = 11`.
- Mode 3 `GameMode11_LoadSublevel_GameMode03Entry` (`src/smw_00.c:1293`) →
  `GameMode11_LoadSublevel_0096CF(0, 0xEB)` (`src/smw_00.c:1304`): sets `misc_intro_level_flag =
  0xEB`, `ow_players_map[0] = 0`, then calls `GameMode11_LoadSublevel_0096D5` (`src/smw_00.c:1310`,
  mode table index 17): `LoadLevel()`, `InitializeLevelRAM()`, camera init, `LoadSublevel()`,
  music setup, `++misc_game_mode` → 18.
- Mode 18 `GameMode12_PrepareLevel` (`src/smw_00.c`): PPU settings, tilemaps, graphics, palettes,
  `++misc_game_mode` → 19 (mosaic fade) → 20 `GameMode14_InLevel` — in-level control.
- Ticket 004 keeps that level-load path but enters it directly from the first game frame
  (`OwBootStep()` hook in `InitAndMainLoop_ProcessGameMode`, the single game-file edit): no
  title, file select, player select or overworld map ever runs.

## Level choice

Picked: **level 0x01** — the fixed boot level for ticket 004, named by number only. The asset
name decode (throwaway script, not committed) proved unreliable: level 0x01 is probably Vanilla
Secret 2, not what the decode claimed, so the level is identified by number alone.
`kOwBootLevel = 0x01` (`src/ow_mode.c:22`).

## How level selection actually works (the discovery)

`LoadLevel()` (`src/smw_05.c:2339`), `counter_sublevels_entered == 0` branch
(`src/smw_05.c:2376-2397`):

```c
v2 = misc_intro_level_flag;
if (!misc_intro_level_flag) {           // only when the intro flag is 0:
  ... v4 = player's map grid position;  //   read the overworld tile table
  v2 = ow_level_number_of_each_tiletbl[v4];   // (g_ram+0xD000, filled by
  ow_level_number_lo = v2;              //   LoadOverworldLayer1AndEvents)
}
if (v2 >= 0x25) v2 -= 0x24;
r14w = (ow_players_map[0] != 0) << 8 | v2;
r14w = LmHook_LoadLevelInfo_C(r14w);    // src/lm.c:1856: returns a unchanged
                                        // when misc_intro_level_flag != 0
```

Three ways in, two traps:

- **Intro flag = 0 (trap):** the table read runs at the player's map grid position. At a fresh
  new-game save-buffer position the table entry is 0 (verified empirically: gridx=6, gridy=7 →
  `ow_level_number_of_each_tiletbl[118] = 0`), so level 0 loads — garbage. This was the first
  attempt and it failed.
- **Intro flag = 0xEB (trap):** `0xEB >= 0x25` → `0xEB - 0x24 = 199`. Index 199 is valid in the
  512-entry level tables, but it is the **title-demo level**, not a world level. This is exactly
  what the stock boot uses to play the demo (verified: plain `./smw` loads `r14w=199`).
- **Intro flag = 1 (chosen):** `1 < 0x25`, `ow_players_map[0] = 0` → `r14w = 1`, and
  `LmHook_LoadLevelInfo_C` returns it unchanged because the intro flag is nonzero. Level 0x01
  loads directly, with no dependence on the overworld tables or the map position. Verified
  empirically:
  `LL: r14w=1`, mode reaches 20, Mario controllable.

Supporting writes:

- `flag_show_player_start = 1` (`g_ram+0x141D`) does two things: it stops `InitializeLevelRAM`
  from running the no-Yoshi pipe cutscene (`PlayerState0A_NoYoshiCutscene` → mode 15 → re-entry),
  and it stops `LoadLevel` (`src/smw_05.c:2481`) from swapping in the generic pipe-entrance
  screens (`kEntranceData`) instead of the level's real start position.
- `ow_players_map[0] = 0` (submap 0) keeps the `kOwSubmapTileset_04DC02` index in
  range inside `LoadOverworldLayer1AndEvents` — which `0096D5` itself calls when
  `!counter_sublevels_entered && flag_show_player_start`.
- `misc_game_mode = 17` before calling `0096D5`: the function is the body of mode 17 and ends
  with `++misc_game_mode`. The stock flow gets to 17 by incrementing through the mode table;
  `SmwVectorReset` left the mode at 0, so without this the trailing `++` lands on 1 (Nintendo
  presents) instead of 18. First attempt without it silently reset the game.

## RAM variables written by the boot path

Direct writes in `OwBoot()` (`src/ow_mode.c`):

| Variable | Address | Value |
|---|---|---|
| `io_music_ch1` | `g_ram+0x1DFB` | `0x80` (mute, as player select), then `0` after the music bank upload |
| `players_lives[1]` | `g_ram+0xDB5` | `-1` |
| `players_lives[0]` | `g_ram+0xDB4` | `4` (single player; the `do/while` loop mirrors `GameMode0A_PlayerSelect_Entry2`) |
| `player_current_life_count` | `g_ram+0xDBE` | `4` |
| `player_current_coin_count` | `g_ram+0xDBF` | `0` |
| `yoshi_carry_over_levels_flag` | `g_ram+0xDC1` | `0` |
| `player_current_power_up` | `g_ram+0x19` | `0` (small Mario) |
| `flag_show_continue_and_end` | `g_ram+0x13C9` | `0` |
| `players_coins` (2 B) | `g_ram+0xDB6` | `0` |
| `players_power_up` (2 B) | `g_ram+0xDB8` | `0` |
| `players_has_yoshi` (2 B) | `g_ram+0xDBA` | `0` |
| `player_current_item_box` (2 B) | `g_ram+0xDC2` | `0` |
| `player_mario_bonus_stars` (2 B) | `g_ram+0xF48` | `0` |
| `player_mario_score_lo` (2 B) | `g_ram+0xF34` | `0` |
| `player_luigi_score_lo` (2 B) | `g_ram+0xF37` | `0` |
| `player_mario_score_hi` | `g_ram+0xF36` | `0` |
| `player_luigi_score_hi` | `g_ram+0xF39` | `0` |
| `misc_exit_level_action` | `g_ram+0xDD5` | `0` |
| `player_current_character` | `g_ram+0xDB3` | `0` (Mario) |
| `ow_players_map[0]` | `g_ram+0x1F11` | `0` (submap 0) |
| `flag_show_player_start` | `g_ram+0x141D` | `1` |
| `misc_intro_level_flag` | `g_ram+0x109` | `0x01` (level selection, see above) |
| `ow_level_number_lo` | `g_ram+0x13BF` | `0x01` (downstream code reads it) |
| `misc_game_mode` | `g_ram+0x100` | `17` (so `0096D5`'s trailing `++` lands on 18) |

Via helper calls:

- `SmwVectorReset()`: `misc_game_mode = 0`, first 8 KB of RAM cleared, reset-vector table
  (`g_ram+0x18000`), SPC registers (`RtlApuWrite`).
- `InitializeSaveData()`: `ow_save_buffer` (`g_ram+0x1F49`, 141 bytes) — zeroed then
  initialized (level flags, overworld player position).
- `LoadSaveBufferData()`: `ow_level_tile_settings` (`g_ram+0x1EA2`, 141 bytes) — copy of
  `ow_save_buffer`; `LoadLevel` reads it, without it the tile settings are garbage.
- `HandleSPCUploads_StrtSPCMscUpld(kSpcLevelMusicBank)`: uploads the level music bank to the SPC
  and zeroes `io_sound_ch1..+8` (`g_ram+0x1DF9`), `unusedram_7e1dfd..+8` (`g_ram+0x1DFD`) and the
  SPC registers.
- `SmwAlternatingNewGame()` (`src/smw_player_setup.c:560`): host-side state only
  (`g_alt`, `g_alt_players`); no `g_ram` writes when not alternating players.
- `GameMode11_LoadSublevel_0096D5()`: the stock level-load chain — writes all the level state
  (player position, camera, sprite lists, tilemaps, …). Same as stock; not enumerated here.

## Music compensation

With the intro flag set and `flag_show_player_start` set, two stock steps skip their work:

- `HandleSPCUploads_008134` (`src/smw_00.c`) skips the level music bank upload when
  `flag_show_player_start | misc_intro_level_flag` is nonzero.
- The music tail of `0096D5` (`io_music_ch1 = misc_music_register_backup`) is skipped via
  `goto LABEL_14` when `misc_intro_level_flag` is nonzero and not `0xE9`.

`OwBoot()` does both jobs itself before calling `0096D5`: `HandleSPCUploads_StrtSPCMscUpld(
kSpcLevelMusicBank)` and `io_music_ch1 = 0` (a normal level entry ends with `io_music_ch1 = 0`;
the player-select state had left `0x80` = mute).

## Known side effects (documented, out of scope for 004)

- Level exit: `GameMode0C_LoadOverworld` (`src/smw_00.c:2165`) sees the nonzero intro flag →
  `timer_title_screen_input_timer = -80`, `ow_players_map[0] = 0`, mode 16. Returning to the
  overworld after finishing the level differs from stock; a later ticket must reset the intro
  flag on level exit.
- The level music bank is uploaded by `OwBoot()` itself (see above), so the level should have
  its stock music; not verifiable headlessly on this machine.

## Verification (this machine, no screenshots possible)

- `make -j8`: builds with no compiler warnings (`-Werror` on). The only warning is a pre-existing
  `ld: warning: reducing alignment of section __DATA,__common ...` — reproduced identically from
  the clean main-repo baseline (`/Users/bigman/Github/smw`), unrelated to this change.
- `make test`: passes. The test target links the pure open-world modules; `src/ow_mode.c` is
  filtered out of `OW_SRCS` because it includes game headers (`src/types.h`'s
  `#pragma warning` fails under the tests' `-Werror`). Rule: `src/ow_mode.c` is the only
  open-world file that may include game headers.
- `./smw --open-world 1234` (instrumented build, trace since removed): mode 18 at frame 0,
  mode 19 (fade) frames 1–9, **mode 20 (in-level) by frame 60 (~1 s, well under the 5 s bar)**;
  modes 4/8/10/16 (title/file select/player select/overworld) never appear. With RIGHT held
  (injected through the real input path, `g_input_state` bit 7): Mario walks x 16 → 42 → 117 →
  186, then `player_current_state = 9` (`DamagePlayer_PitFall`) — he runs into the level's first
  pit, which confirms the real level geometry loaded. No crash.
- `./smw` (no flag): unchanged — mode 0 → 1 → 5, stock title demo plays (loads `r14w=199`),
  process stays alive, no output, no crash. `g_ow_active` is false so none of the new code runs.
- RAM comparison: the built-in comparison (`RunOneFrameOfGame_Both`, `src/common_cpu_infra.c:315`,
  the only path that increments `g_got_mismatch_count` and prints `Verify failure!`) needs the
  original ROM (`RM_BOTH`). No ROM exists on this machine (`*.sfc` is gitignored and none is
  present), so `SnesInit` runs native-only (`RM_MINE`) and the comparison never runs. Neither run
  printed `Verify failure!` and no `saves/*-bug-*.sav` snapshots were written. **With the flag a
  mismatch is expected later (once a ROM is available) — it does not appear here only because the
  comparison cannot run without the ROM.**

## Visual check for the owner

Run `./smw --open-world 1234`: after a moment of black you should see a fade-in straight into
level 0x01, with Mario standing at the level start. No Nintendo presents, no title screen, no
file select, no overworld map. Hold Right: Mario walks (and will eventually fall into the first
pit). `./smw` without the flag must still show the normal boot: Nintendo presents → title →
file select.

## Bug: no Mario on screen (fixed on `ow/004b-mario`)

Symptom: `./smw --open-world 1234` showed the level and two winged Koopas but no Mario.

Cause: Mario was fine in position (x=16, y=352, camera y=192, so screen y=160; grounded, `player_current_state` 0) and
his OAM entries were on screen (x=16, y=160/176, tiles 00/02). His tile graphics were blank: the stock boot
decompresses GFX32/33 (Mario's graphics) into `g_ram+0x2000` in mode 1 (`GameMode01_ShowNintendoPresents` ->
`GraphicsDecompressionRoutines_DecompressGFX32And33`), which `OwBoot` skips. `UploadPlayerGFX` then copied zeros to
sprite VRAM 0x6000 (checked: 0 nonzero words before, 247 after).

Fix: `OwBoot` calls `GraphicsDecompressionRoutines_DecompressGFX32And33()` after `SmwVectorReset()`.

Trace (temporary, removed): with the fix and RIGHT injected from frame 100, x 16 -> 29 -> 54 -> 78 -> 103 -> 128 -> 153,
y constant at 352, camera x scrolls from 24, then pit fall (state 9) at x~159 as before.
