// Open-world level fill (ticket 005).
// Tile table index of column x, row y in a horizontal level: (x >> 4) * 0x1B0 + y * 16 + (x & 15), added to
//   blocks_map16_table_lo (low bytes) / blocks_map16_table_hi (high bytes). 0x1B0 = 27 rows * 16 columns per screen.
//   The stock (non-Lunar-Magic) game uses this fixed layout; L1_Screen_Lo/Hi are only filled for LM ROMs.
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_store.h"
#include "ow_world.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

// Tileset 1 (the boot level) numbers. Each is a page-1 Map16 with acts-like low byte 0x11..0x6D: the player block code
// treats those as flat solid on every side (0x100..0x10F are ledges, solid from above only, so not used), and none is a
// hurt, hit or special block. Grass 0x14A is a ledge-top piece, dirt 0x14E the ground fill with a bottom band, stone 0x130
// the gray cement block. (0x1E6, 0x1F0, 0x1EB and the level's 0x03F fill are not solid: Mario falls through them.)
uint16_t OwTileToMap16(uint8_t t) {
  switch (t) {
  case kOwGrass: return 0x14A;
  case kOwDirt: return 0x14E;
  case kOwStone: return 0x130;
  default: return 0x25;  // The level's blank tile.
  }
}

// Reverse of OwTileToMap16 for the level table; anything else reads as air.
uint8_t OwMap16ToTile(uint16_t m) {
  switch (m) {
  case 0x14A: return kOwGrass;
  case 0x14E: return kOwDirt;
  case 0x130: return kOwStone;
  default: return kOwAir;
  }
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

bool OwEditRoom(void) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  TableToWindow(win);
  return OwStoreCountAfterFlush(&g_ow.edits, g_ow.seed, g_ow.window_x0, win) < kOwMaxEdits;
}

void OwSpawnPlayer(void) {
  player_xpos = 16 * 16;
  player_ypos = OwSurfaceRow(g_ow.seed, g_ow.window_x0 + 16) * 16 - 32;  // Small Mario's ypos is 32 above his feet.
}
