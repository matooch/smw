// Spike S2 (ticket 019): shift every world X position in the game by whole screens.
// The list is the proof for docs/open-world/spikes/S2-positions.md; OwRebaseStep (ow_level.c) calls OwShiftWorld.
//
// SMW stores a world X as a 16-bit value, or as a low byte plus a high byte (the screen number). A shift of
// N screens (N * 256 px) leaves every low byte alone, so only 16-bit values and high bytes change.
//
// SMW_OW_SHIFT_TEST=1  scripted pad + a carried shell + a Yoshi; every 120 frames shift +16 / -16 screens
//                      (and swap the two halves of the tile table, so the world looks the same); run with
//                      SMW_OW_SELFCHECK=1 to prove the shift is deterministic.
// SMW_OW_SHIFT_TEST=2  same scene, no shifting loop; every 100 frames run 60 frames twice (plain, and shifted
//                      out and back) and report every RAM byte that differs: a missed variable.
// SMW_OW_SHIFT_TEST=3  the scene alone (baseline).
// SMW_OW_SHIFT_TEST=4  the diff run with a shift of zero: shows what a replay alone changes.
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_mode.h"
#include "ow_spawn.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "coop.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/snes.h"
#include "snes/cpu.h"
#include "snes/dma.h"
#include "snes/cart.h"
#include "snes/ppu.h"
#include "util.h"
#include "snes/saveload.h"

static void Hi(uint8 *p, int n, int s) {  // Screen-number bytes: tables of high bytes.
  while (n--)
    *p++ += s;
}

static void W(void *p, int px) {  // One 16-bit position (or a tile column index when px is in tiles).
  uint16 v;
  memcpy(&v, p, 2);
  v += px;
  memcpy(p, &v, 2);
}

// Spike S5 (ticket 033): a Y position stored as a low byte plus a high byte (the screen number). A shift of
// rows * 16 px changes the low byte too (16 px is not a multiple of 256) unless rows is a multiple of 16, so
// each entry is rebuilt as a 16-bit value, shifted, and split back. This is the Y twin of Hi().
static void YHiLo(uint8 *lo, uint8 *hi, int n, int px) {
  for (int k = 0; k < n; k++) {
    uint16 v = (uint16)(hi[k] << 8 | lo[k]) + px;
    lo[k] = (uint8)v;
    hi[k] = (uint8)(v >> 8);
  }
}

// Negative control: SMW_OW_SHIFT_OMIT=<mask> leaves groups out (1 sprite high bytes, 2 camera streaming, 4 Yoshi x,
// 8 layer 2, 16 co-op state), so the diff run must report them.
static int Omit(void) {
  static int m = -1;
  if (m < 0)
    m = getenv("SMW_OW_SHIFT_OMIT") ? atoi(getenv("SMW_OW_SHIFT_OMIT")) : 0;
  return m;
}

// Moves the world by `screens` screens (+ is right). Positions only; the tile table is the caller's job.
void OwShiftWorld(int screens) {
  int px = screens * 256;
  int px2 = flag_layer2_horiz_scroll_level_setting == 0 ? 0 : flag_layer2_horiz_scroll_level_setting == 1 ? px : px / 2;
  int col = screens * 16, col2 = px2 / 16;

  // Player 1 (the loaded player context) and the camera.
  W(&player_xpos, px);
  W(&player_current_xpos, px);
  W(&player_cape_hitbox_x, px);
  if (!(Omit() & 4)) W(&yoshi_xpos, px);
  W(&player_on_tilting_platform_xpos, px);
  W(&blocks_xpos, px);  // Scratch left by the last block touch; shifted so the byte image matches.
  W(&mirror_current_layer1_xpos, px);
  W(&misc_layer1_pos[0].x, px);
  if (!(Omit() & 8)) W(&mirror_current_layer2_xpos, px2);
  if (!(Omit() & 8)) W(&misc_layer1_pos[1].x, px2);
  if (flag_layer3_tide_level)
    W(&mirror_layer3_xpos, px);
  // The second interactive layer's offset from layer 1 (layer 2 or 3 minus layer 1), recomputed every frame.
  W(&misc_second_level_layer_xpos, (flag_layer3_tide_level ? 0 : px2) - px);

  // Scroll streaming: the column last uploaded (-1 = none) and the tile column being buffered.
  if (!(Omit() & 2) && camera_xy_layer1_vramupd_left_up != 0xffff) W(&camera_xy_layer1_vramupd_left_up, px);
  if (camera_xy_layer1_vramupd_right_down != 0xffff) W(&camera_xy_layer1_vramupd_right_down, px);
  if (camera_xy_layer2_vramupd_left_up != 0xffff) W(&camera_xy_layer2_vramupd_left_up, px2);
  if (camera_xy_layer2_vramupd_right_down != 0xffff) W(&camera_xy_layer2_vramupd_right_down, px2);
  W(&camera_layer1_row_column_to_update_left_up, col);
  W(&camera_layer1_row_column_to_update_right_down, col);
  W(&camera_layer2_row_column_to_update_left_up, col2);
  W(&camera_layer2_row_column_to_update_right_down, col2);

  // Normal sprites (12 slots): low byte in 0xE4, high byte in 0x14E0.
  if (!(Omit() & 1)) Hi(spr_xpos_hi, 12, screens);
  // Bounce, score, extended, shooter, block-coin, minor-extended and cluster sprites: high bytes.
  Hi(bounce_spr_xpos_hi, 4, screens);
  Hi(bounce_spr_hitbox_x_hi, 4, screens);
  Hi(score_spr_xpos_hi, 6, screens);
  Hi(ext_spr_xpos_hi, 10, screens);
  Hi(shooter_spr_xpos_hi, 8, screens);
  Hi(block_coin_spr_xpos_hi, 4, screens);
  Hi(mextspr_xpos_hi, 12, screens);
  Hi(cluster_spr_xpos_hi, 20, screens);
  // Boo ring centres (two rings).
  Hi(&cluster_spr04_boo_ring1_center_xpos_hi, 2, screens);

  // Per-screen tables (item memory, subscreen exits) are the caller's job, like the tile table: OwRebaseStep moves
  // them, SwapTileHalves swaps them.

  // Co-op state kept outside g_ram, and the other players' saved contexts.
  if (!(Omit() & 16)) SmwShiftCoopState(screens);
}

// Ticket 103 (docs/open-world/spikes/S5-vertical.md): shift every world Y position by whole rows (+ moves things down).
// A row is 16 px, so px = rows * 16. Unlike the X shift, a row shift is NOT a multiple of 256 px (unless rows is
// a multiple of 16), so the low bytes of the lo/hi sprite tables change too: YHiLo rebuilds each entry as a
// 16-bit value. Positions only; the tile table is the caller's job (OwVerticalRebase regenerates it).
void OwShiftWorldY(int rows) {
  int px = rows * 16;
  int px2 = flag_layer2_vert_scroll_level_setting == 0 ? 0 : flag_layer2_vert_scroll_level_setting == 1 ? px : px / 2;

  // Player 1 (the loaded player context) and the camera.
  W(&player_ypos, px);
  W(&player_current_ypos, px);
  W(&player_cape_hitbox_y, px);
  W(&yoshi_ypos, px);
  W(&player_on_tilting_platform_ypos, px);
  W(&blocks_ypos, px);  // Scratch left by the last block touch; shifted so the byte image matches.
  W(&mirror_current_layer1_ypos, px);
  W(&misc_layer1_pos[0].y, px);
  W(&mirror_current_layer2_ypos, px2);
  W(&misc_layer1_pos[1].y, px2);
  if (flag_layer3_tide_level)
    W(&mirror_layer3_ypos, px);
  // The second interactive layer's offset from layer 1 (layer 2 or 3 minus layer 1) and the per-level layer 2
  // vertical offset the camera adds to a scaled layer 1 (smw_00.c:6409). Both are differences: add px2 - px.
  W(&misc_second_level_layer_ypos, (flag_layer3_tide_level ? 0 : px2) - px);
  W(&camera_layer2_ypos_relative_to_layer1, (flag_layer3_tide_level ? 0 : px2) - px);

  // Normal sprites (12 slots): low byte in 0xD8, high byte in 0x14D4.
  YHiLo(spr_ypos_lo, spr_ypos_hi, 12, px);
  OwShiftWigglerY(spr86_wiggler_segment_pos_table, OwWigglerBanks(spr_current_status, spr_spriteid), px);
  // Bounce, score, extended, shooter, block-coin, minor-extended and cluster sprites.
  YHiLo(bounce_spr_ypos_lo, bounce_spr_ypos_hi, 4, px);
  YHiLo(bounce_spr_hitbox_y_lo, bounce_spr_hitbox_y_hi, 4, px);
  YHiLo(score_spr_ypos_lo, score_spr_ypos_hi, 6, px);
  YHiLo(ext_spr_ypos_lo, ext_spr_ypos_hi, 10, px);
  YHiLo(shooter_spr_ypos_lo, shooter_spr_ypos_hi, 8, px);
  YHiLo(block_coin_spr_ypos_lo, block_coin_spr_ypos_hi, 4, px);
  YHiLo(mextspr_ypos_lo, mextspr_ypos_hi, 12, px);
  YHiLo(cluster_spr_ypos_lo, cluster_spr_ypos_hi, 20, px);
  // Smoke sprites have a low byte only; a row shift wraps it like the camera's low byte.
  for (int k = 0; k < 4; k++)
    smoke_spr_ypos_lo[k] += (uint8)px;
  // Boo ring centres (two rings): ring 1 at 0xFB6/0xFB8, ring 2 at 0xFB7/0xFB9.
  YHiLo(&cluster_spr04_boo_ring1_center_ypos_lo, &cluster_spr04_boo_ring1_center_ypos_hi, 2, px);

  // Co-op state kept outside g_ram, and the other players' saved contexts.
  SmwShiftCoopStateY(rows);
}

// Test only: a 16-screen shift is a swap of the two halves of the 32-screen tile table (and of the per-screen
// tables), so the level looks the same one half-world away.
static void SwapTileHalves(void) {
  enum { kHalf = 16 * 0x1b0 };
  for (int i = 0; i < kHalf; i++) {
    uint8 t = blocks_map16_table_lo[i]; blocks_map16_table_lo[i] = blocks_map16_table_lo[i + kHalf]; blocks_map16_table_lo[i + kHalf] = t;
    t = blocks_map16_table_hi[i]; blocks_map16_table_hi[i] = blocks_map16_table_hi[i + kHalf]; blocks_map16_table_hi[i + kHalf] = t;
  }
  // Item memory: 4 bytes per screen, 128 bytes per set; subscreen exits: 1 byte per screen, 32 each.
  for (int set = 0; set < 3; set++)
    for (int i = 0; i < 64; i++) {
      uint8 *m = misc_item_memory_bits + set * 0x80;
      uint8 t = m[i]; m[i] = m[i + 64]; m[i + 64] = t;
    }
  for (int i = 0; i < 16; i++) {
    uint8 t = misc_subscreen_exit_entrance_number_lo[i]; misc_subscreen_exit_entrance_number_lo[i] = misc_subscreen_exit_entrance_number_lo[i + 16]; misc_subscreen_exit_entrance_number_lo[i + 16] = t;
    t = misc_subscreen_exit_properties[i]; misc_subscreen_exit_properties[i] = misc_subscreen_exit_properties[i + 16]; misc_subscreen_exit_properties[i + 16] = t;
  }
}

static int TestMode(void);

// Shift out to the far half of the world, or back, whichever keeps the player inside the 32 screens.
static int ShiftTestOut(void) {
  if (TestMode() == 4)  // Control: the same replay with no shift at all.
    return 0;
  int s = (int16)player_xpos < 16 * 256 ? 16 : -16;
  OwShiftWorld(s);
  SwapTileHalves();
  return s;
}

static void ShiftTestBack(int s) {
  if (TestMode() == 4)
    return;
  OwShiftWorld(-s);
  SwapTileHalves();
}

// ---- The scene: a scripted pad, a shell to carry and a Yoshi. Everything is a function of the frame counter.

static int TestMode(void) {
  static int mode = -1;
  if (mode < 0)
    mode = getenv("SMW_OW_SHIFT_TEST") ? atoi(getenv("SMW_OW_SHIFT_TEST")) : 0;
  return mode;
}

static int Scene(void) {  // SMW_OW_SHIFT_SCENE: unset = shell + Yoshi, 1 = riding Yoshi, 2 = a zoo of sprites.
  static int v = -1;
  if (v < 0)
    v = getenv("SMW_OW_SHIFT_SCENE") ? atoi(getenv("SMW_OW_SHIFT_SCENE")) : 0;
  return v;
}

static void SpawnSprite(uint8 id, uint8 status, int x, int y) {
  uint8 k = FindFreeNormalSpriteSlot_HighPriority();
  if (k == 0xff)
    return;
  SetSprXYPos(k, x, y);
  spr_current_status[k] = status;
  spr_spriteid[k] = id;
  InitializeNormalSpriteRAMTables(k);
  spr_load_status_table_index[k] = 0xff;
}

enum { kSceneStart = 240 };

static uint8 PadHold1(uint32 f) {  // Right for 5 s, left for 5 s; Y held (run, carry); B jumps every 50 frames.
  uint8 h = ((f - kSceneStart) / 300 & 1) ? 0x02 : 0x01;
  h |= 0x40;
  if ((f - kSceneStart) % 50 < 22)
    h |= 0x80;
  return h;
}

static void SceneStep(void) {
  uint32 f = snes_frame_counter;
  if (misc_game_mode != 20 || f < kSceneStart)
    return;
  if (f == kSceneStart) {
    // Small Mario's ypos is 32 above his feet. SMW_OW_SHIFT_SCENE=1: Mario drops onto a Yoshi and rides it.
    if (Scene() == 5) {  // Spike 091: 12 Goombas 40 px apart from 200 px left of the camera, on Mario's row; log who walks.
      for (int i = 0; i < 12; i++)
        SpawnSprite(0x0f, 8, (int16)mirror_current_layer1_xpos - 200 + 40 * i, (int16)player_ypos + 10);
    } else if (Scene() == 4) {  // Spike 091: Boos just below the bottom edge of the native screen, 8 px apart from 224 down.
      for (int i = 0; i < 12; i++)
        SpawnSprite(0x37, 8, (int16)mirror_current_layer1_xpos + 24 + 20 * i, (int16)mirror_current_layer1_ypos + 224 + 8 * i);
    } else if (Scene() == 3) {  // Spike 091: a column of still sprites from 132 px above Mario to 132 px below (Boos, 12 slots).
      for (int i = 0; i < 12; i++)
        SpawnSprite(0x37, 8, (int16)player_xpos + (i & 1 ? 56 : -56) + 8 * (i >> 1), (int16)player_ypos - 132 + 24 * i);
    } else if (Scene() == 2) {
      // A zoo: one of many sprite kinds, spread over the next screen, with Mario made invincible below.
      static const uint8 kZoo[] = {0x0f, 0x0d, 0x1e, 0x37, 0x86, 0x91, 0x26, 0x1c, 0x2c, 0x3e, 0x04};
      for (int i = 0; i < (int)sizeof(kZoo); i++)
        SpawnSprite(kZoo[i], 8, (int16)player_xpos + 60 + 40 * i, (int16)player_ypos - (i & 1) * 40);
    } else if (Scene() == 1) {
      SpawnSprite(0x35, 8, (int16)player_xpos, (int16)player_ypos);
      player_ypos -= 40;
    } else {
      SpawnSprite(0x04, 0xb, (int16)player_xpos, (int16)player_ypos);        // A green shell, carried (status 11).
      SpawnSprite(0x35, 8, (int16)player_xpos + 100, (int16)player_ypos);    // A Yoshi ahead.
    }
  }
  if ((Scene() == 3 || Scene() == 4) && f == kSceneStart + 10) {  // Spike 091: where did each Boo end up and did it get OAM tiles?
    for (int k = 0; k < 12; k++) {
      int sy = (int16)(GetSprYPos(k) - mirror_current_layer1_ypos), oam = spr_oamindex[k];
      printf("cam %d,%d mario %d,%d boo %2d status %d screen_y %4d yoff %d oam_y %3d\n", (int16)mirror_current_layer1_xpos, (int16)mirror_current_layer1_ypos, (int16)player_xpos, (int16)player_ypos, k, spr_current_status[k], sy, spr_yoffscreen_flag[k],
             g_ram[0x201 + oam]);
    }
    fflush(stdout);
  }
  if (Scene() == 5 && (f == kSceneStart + 5 || f == kSceneStart + 140)) {
    static int r0[12];
    for (int k = 0; k < 12; k++) {
      int r = (int16)(GetSprXPos(k) - mirror_current_layer1_xpos);
      if (f == kSceneStart + 5)
        r0[k] = r;
      else
        printf("goomba %2d status %d rel_x %4d -> %4d (y %d)\n", k, spr_current_status[k], r0[k], r, (int16)GetSprYPos(k));
    }
    fflush(stdout);
  }
  if (Scene() == 2)
    timer_star_power = 0xff;
  uint8 h = PadHold1(f), p = h & ~PadHold1(f - 1);
  io_controller_hold1 = h;
  io_controller_press1 = p;
  io_controller_hold2 = 0;
  io_controller_press2 = 0;
}

void OwShiftTestStep(void) {
  if (!TestMode() || !g_ow.booted)
    return;
  SceneStep();
  uint32 f = snes_frame_counter;
  if (getenv("SMW_OW_SHIFT_LOG") && f % 120 == 119)
    printf("shift hash: frame %u %08x\n", f, CoopGameplayHash());
  if (getenv("SMW_OW_SHIFT_LOG") && f % 60 == 0) {
    printf("shift log: frame %u layout %02x l2h %d l2v %d tide %d mode %d x %d y %d cam %d carry %d yoshi %d sprites", f,
           misc_level_layout_flags, flag_layer2_horiz_scroll_level_setting, flag_layer2_vert_scroll_level_setting, flag_layer3_tide_level, misc_game_mode, (int16)player_xpos,
           (int16)player_ypos, (int16)mirror_current_layer1_xpos, player_carrying_something_flag1, player_riding_yoshi_flag);
    for (int k = 0; k < 12; k++)
      if (spr_current_status[k])
        printf(" [%d: id %02x st %d x %d]", k, spr_spriteid[k], spr_current_status[k], (spr_xpos_hi[k] << 8 | spr_xpos_lo[k]));
    printf("\n");
    fflush(stdout);
  }
  if (TestMode() == 1 && misc_game_mode == 20 && f > kSceneStart && f % 120 == 0) {
    // The player is in the near half (x < 16 screens) before a shift out and in the far half before the way back.
    int s = (int16)player_xpos < 16 * 256 ? 16 : -16;
    OwShiftWorld(s);
    SwapTileHalves();
  }
}

// ---- Mode 2: run 60 frames plain, then the same 60 frames shifted out and back, and diff RAM.

enum { kDiffPeriod = 100, kDiffFrames = 60 };
typedef struct DiffFrame { uint32_t controllers; uint16 extra[kOwPlayers - 2]; uint8_t apu_port2; OwPad ow[kOwPlayers]; } DiffFrame;

// SMW_OW_SHIFT_LAYOUT=1: print where each part of the rollback state starts, to read the "state offset" lines.
typedef struct Counter { SaveLoadInfo base; size_t n; } Counter;
static void Count(SaveLoadInfo *sli, void *d, size_t n) { ((Counter *)sli)->n += n; }
static void PrintLayout(void) {
  Counter c = { { &Count }, 4 };
  Snes *snes = g_snes;
  printf("state layout: cpu %zu", c.n);
  cpu_saveload(snes->cpu, &c.base); printf(" dma %zu", c.n);
  dma_saveload(snes->dma, &c.base); printf(" ppu %zu", c.n);
  ppu_saveload(snes->ppu, &c.base); printf(" cart %zu", c.n);
  cart_saveload(snes->cart, &c.base); printf(" snes-regs %zu", c.n);
  c.n += offsetof(Snes, openBus) + 1 - offsetof(Snes, hPos); printf(" ram %zu", c.n);
  c.n += 0x20000 + 4; printf(" ppu2 %zu", c.n);
  ppu_saveload(g_my_ppu, &c.base); printf(" alt %zu", c.n);
  SmwAlternatingSaveLoad(&c.base); printf(" simultaneous %zu", c.n);
  SmwSimultaneousSaveLoad(&c.base); printf(" ow %zu end\n", c.n);
}

// Everything the rollback state holds besides g_ram (co-op state, the other players' contexts, the CPU and PPU).
static int StateDiff(const ByteArray *a, const ByteArray *b) {
  int n = a->size != b->size ? -1 : 0;
  for (size_t i = 0; n >= 0 && i < a->size; i++)
    if (a->data[i] != b->data[i] && n++ < 16)
      printf("  state offset %zu plain %02x shifted %02x\n", i, a->data[i], b->data[i]);
  return n;
}

static void Report(const uint8 *a, const uint8 *b, uint32 frame, bool vram_ok, int state_diff) {
  int n = 0;
  printf("shift diff: frame %u, vram %s, rollback state bytes differ: %d\n", frame, vram_ok ? "same" : "DIFFERENT", state_diff);
  for (int i = 0; i < (int)sizeof(g_ram); i++) {
    if (a[i] == b[i])
      continue;
    if (n++ < 80)
      printf("  ram %05x plain %02x shifted %02x\n", i, a[i], b[i]);
  }
  printf("shift diff: frame %u, %d bytes differ\n", frame, n);
  fflush(stdout);
}

void OwShiftTestAfterFrame(uint32_t inputs) {
  if ((TestMode() != 2 && TestMode() != 4) || !g_ow.booted)
    return;
  static ByteArray state, plain_state, shifted_state;
  static DiffFrame rec[kDiffFrames];
  static int tick, recorded;
  static bool saved;
  static uint8 ram_plain[sizeof(g_ram)];
  static uint16 vram_plain[0x8000];
  if (!saved) {
    if (misc_game_mode != 20 || snes_frame_counter < kSceneStart + 30 || ++tick < kDiffPeriod)
      return;
    tick = recorded = 0;
    RtlSaveRollbackState(&state);
    saved = true;
    return;
  }
  rec[recorded++] = (DiffFrame){ .controllers = inputs, .apu_port2 = g_ram[kSmwRam_APUI02] };
  for (int p = 2; p < kOwPlayers; p++) rec[recorded - 1].extra[p - 2] = RtlLocalPlayerInput(p);
  memcpy(rec[recorded - 1].ow, RtlOwPad(0), sizeof(rec[0].ow));
  if (recorded < kDiffFrames)
    return;
  uint32 counter = snes_frame_counter;
  if (getenv("SMW_OW_SHIFT_LAYOUT"))
    PrintLayout();
  memcpy(ram_plain, g_ram, sizeof(g_ram));
  memcpy(vram_plain, g_snes->ppu->vram, sizeof(vram_plain));
  uint16 cg_plain[8]; memcpy(cg_plain, g_my_ppu->cgram, sizeof(cg_plain));
  RtlSaveRollbackState(&plain_state);
  RtlLoadRollbackState(&state);
  int s = ShiftTestOut();
  for (int i = 0; i < kDiffFrames; i++) {
    RtlCoopInput in = { .controllers = rec[i].controllers, .apu_port2 = rec[i].apu_port2, .rollback = true };
    memcpy(in.extra, rec[i].extra, sizeof(in.extra));
    memcpy(in.ow, rec[i].ow, sizeof(in.ow));
    RtlRunCoopFrame(&in, true);
    g_rtl_game_info->draw_ppu_frame();
  }
  bool vram_ok = memcmp(vram_plain, g_snes->ppu->vram, sizeof(vram_plain)) == 0;
  ShiftTestBack(s);
  RtlSaveRollbackState(&shifted_state);
  if (getenv("SMW_OW_SHIFT_LAYOUT")) {
    printf("cgram plain:"); for (int i = 0; i < 8; i++) printf(" %04x", cg_plain[i]);
    printf("\ncgram shifted:"); for (int i = 0; i < 8; i++) printf(" %04x", g_my_ppu->cgram[i]);
    printf("\n");
  }
  Report(ram_plain, g_ram, counter, vram_ok, StateDiff(&plain_state, &shifted_state));
  saved = false;
}
