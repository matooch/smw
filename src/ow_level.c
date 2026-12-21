// Open-world level fill (ticket 005).
// Tile table index of column x, row y in a horizontal level: (x >> 4) * 0x1B0 + y * 16 + (x & 15), added to
//   blocks_map16_table_lo (low bytes) / blocks_map16_table_hi (high bytes). 0x1B0 = 27 rows * 16 columns per screen.
//   The stock (non-Lunar-Magic) game uses this fixed layout; L1_Screen_Lo/Hi are only filled for LM ROMs.
#include "ow_level.h"
#include "ow_items.h"
#include "ow_mode.h"
#include "ow_rebase.h"
#include "ow_saveio.h"
#include "ow_store.h"
#include "ow_world.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

// Tileset 1 (the boot level) numbers live in the item registry (src/ow_items.c, ticket 036): each is a page-1
// Map16 with acts-like low byte 0x11..0x6D: the player block code treats those as flat solid on every side
// (0x100..0x10F are ledges, solid from above only, so not used), and none is a hurt, hit or special block.
// Grass 0x14A is a ledge-top piece, dirt 0x14E the ground fill with a bottom band, stone 0x130 the gray cement
// block. (0x1E6, 0x1F0, 0x1EB and the level's 0x03F fill are not solid: Mario falls through them.)
// Blocks without a map16 yet place as nothing (ticket 036): they read as the blank tile.
uint16_t OwTileToMap16(uint8_t t) {
  uint16_t m = OwItem(t)->map16;
  return m ? m : 0x25;  // The level's blank tile.
}

// Reverse of OwTileToMap16 for the level table; anything else reads as air. Only the three
// tiles that exist have a map16, so only those ids are returned (ticket 036).
uint8_t OwMap16ToTile(uint16_t m) {
  for (int t = 1; t <= kOwItemIdMax; t++)
    if (OwItem(t)->map16 == m)
      return t;
  return kOwAir;
}

static int TableOffset(int x, int y) { return (x >> 4) * 0x1b0 + y * 16 + (x & 15); }

void OwLoadWindow(int x0) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  g_ow.window_x0 = x0;
  OwStoreLoad(&g_ow.edits, g_ow.seed, x0, win);
  for (int x = 0; x < kOwWindowW; x++) {
    for (int y = 0; y < kOwWindowH; y++) {
      uint16_t m = OwTileToMap16(win[y][x]);
      int o = TableOffset(x, y);
      blocks_map16_table_lo[o] = m & 0xff;
      blocks_map16_table_hi[o] = m >> 8;
    }
  }
  // The window is 32 screens wide; let collision and the camera use all of it.
  misc_screens_in_lvl = 32;
  camera_last_screen_horiz = 32;
}

void OwFillLevelTable(void) { OwLoadWindow(g_ow.window_x0); }

// The level table as tiles.
static void TableToWindow(uint8_t win[kOwWindowH][kOwWindowW]) {
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++) {
      int o = TableOffset(x, y);
      win[y][x] = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
    }
}

bool OwFlushWindow(void) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  TableToWindow(win);
  return OwStoreFlush(&g_ow.edits, g_ow.seed, g_ow.window_x0, win);
}

bool OwEditsSnapshot(OwWorldEdits *out) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  TableToWindow(win);
  *out = g_ow.edits;
  return OwStoreFlush(out, g_ow.seed, g_ow.window_x0, win);
}

bool OwEditRoom(void) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  TableToWindow(win);
  return OwStoreCountAfterFlush(&g_ow.edits, g_ow.seed, g_ow.window_x0, win) < kOwMaxEdits;
}

void OwSpawnPlayer(void) {
  uint16_t x, y;
  if (OwSaveSpawn(&x, &y)) {  // A loaded save (inside OwBoot only).
    player_xpos = x, player_ypos = y;
    return;
  }
  player_xpos = 16 * 16;
  player_ypos = OwSurfaceRow(g_ow.seed, g_ow.window_x0 + 16) * 16 - 32;  // Small Mario's ypos is 32 above his feet.
}

// The tile at world column wx: from the level table inside the window, else generation plus the stored edits.
uint8_t OwTileAt(int wx, int y) {
  int x = wx - g_ow.window_x0;
  if (x >= 0 && x < kOwWindowW) {
    int o = TableOffset(x, y);
    return OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  }
  uint8_t t;
  if (OwStoreFind(&g_ow.edits, wx, y, &t))
    return t;
  static uint8_t gen[kOwWindowH][kOwWindowW];
  OwGenColumns(g_ow.seed, wx, 1, gen);
  return gen[y][0];
}

// A per-screen table (`per` bytes a screen, 32 screens) moves with the tiles: screen i takes screen i + screens,
// and screens that come in are empty.
static void MoveScreens(uint8 *t, int per, int screens) {
  int n = (32 - abs(screens)) * per, m = abs(screens) * per;
  if (screens > 0) {
    memmove(t, t + m, n);
    memset(t + n, 0, m);
  } else {
    memmove(t + m, t, n);
    memset(t, 0, m);
  }
}

// Called once per frame before the game mode runs (ticket 021). Moves the window by kOwRebaseCols columns when the
// players are far enough along, in one frame: the world, the table and every position change together, so the screen
// shows the same tiles in the same place and VRAM needs no redraw. Layer 1's VRAM is a 512 px ring and layer 2 moves
// at half speed; the shift is a multiple of 4 screens, so every scroll register keeps its low bits and each VRAM
// column already holds the tile the new table puts under it.
void OwRebaseStep(void) {
  int lo = 0x7fff, hi = -0x8000;
  for (int p = 0; p < (g_simultaneous_coop ? g_simultaneous_players : 1); p++) {
    int col = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) >> 4;
    lo = lo < col ? lo : col;
    hi = hi > col ? hi : col;
  }
  int d = OwRebaseDir(g_ow.window_x0, lo, hi);
  if (!d || !OwFlushWindow())
    return;
  if (getenv("SMW_OW_LOG")) {
    printf("ow rebase: frame %u x0 %d -> %d\n", (unsigned)snes_frame_counter, g_ow.window_x0, g_ow.window_x0 + d * kOwRebaseCols);
    fflush(stdout);
  }
  OwLoadWindow(g_ow.window_x0 + d * kOwRebaseCols);
  int screens = d * kOwRebaseCols / 16;
  OwShiftWorld(-screens);
  MoveScreens(misc_item_memory_bits, 4, screens);
  MoveScreens(misc_item_memory_bits + 0x80, 4, screens);
  MoveScreens(misc_item_memory_bits + 0x100, 4, screens);
  MoveScreens(misc_subscreen_exit_entrance_number_lo, 1, screens);
  MoveScreens(misc_subscreen_exit_properties, 1, screens);
}
