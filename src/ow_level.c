// Open-world level fill (ticket 005).
// Tile table index of column x, row y in a horizontal level: (x >> 4) * 0x1B0 + y * 16 + (x & 15), added to
//   blocks_map16_table_lo (low bytes) / blocks_map16_table_hi (high bytes). 0x1B0 = 27 rows * 16 columns per screen.
//   The stock (non-Lunar-Magic) game uses this fixed layout; L1_Screen_Lo/Hi are only filled for LM ROMs.
#include "ow_level.h"
#include "ow_autotile.h"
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

// Tileset 1 (the boot level) numbers. Each is a page-1 Map16 with acts-like low byte 0x11..0x6D: the player block code
// treats those as flat solid on every side (0x100..0x10F are ledges, solid from above only, so not used), and none is a
// hurt, hit or special block. Stone 0x130 is the gray cement block. (0x1E6, 0x1F0, 0x1EB and the level's 0x03F fill are
// not solid: Mario falls through them.) See ow_level.h for the piece numbers.
//
// Ticket 046: grass and dirt do not use fixed numbers; they draw with SMW's own ground pieces, picked from their
// neighbours by OwAutotileAt. Outside the window counts as joined, so no edge appears at the window boundary.

// The Map16 a grass or dirt tile draws with from its neighbour bits (outside the window joins).
uint16_t OwAutotileMap16(uint8_t t, uint8_t neighbours);

uint16_t OwTileToMap16(uint8_t t) {
  switch (t) {
  case kOwGrass: return kMap16PieceSingle;
  case kOwDirt: return kMap16PieceFill;
  case kOwStone: return kMap16Stone;
  default: return kMap16Blank;
  }
}

// Reverse of OwTileToMap16 for the level table: the top, top-left, top-right and single pieces read as grass, the other
// ground pieces as dirt (a block whose cover is dug away then reads as grass, like Minecraft's grass spread). Stone
// stays stone; anything else, the blank tile included, reads as air.
uint8_t OwMap16ToTile(uint16_t m) {
  m = OwBiomeBase(m);
  switch (m) {
  case kMap16PieceTop:  // Also the single: kMap16PieceSingle is this number.
  case kMap16PieceTopLeft:
  case kMap16PieceTopRight: return kOwGrass;
  case kMap16PieceFill:
  case kMap16PieceLeft:  // Also the bottom-left: kMap16PieceBottomLeft is this number.
  case kMap16PieceRight:  // Also the bottom-right: kMap16PieceBottomRight is this number.
  case kMap16PieceInnerTopLeft:
  case kMap16PieceInnerTopRight:
  case kMap16PieceBottom: return kOwDirt;
  case kMap16Stone: return kOwStone;
  default: return kOwAir;
  }
}

static int TableOffset(int x, int y) { return (x >> 4) * 0x1b0 + y * 16 + (x & 15); }

// ---- Ticket 057 prototype (SMW_OW_BIOMEGFX=1): cave-rock ground next to grassland in one frame. ----
// The ground pieces' tiles all sit in FG4 (tile numbers 0x180..0x1FF) with palette row 2, and the pieces are the same
// Map16 numbers in every tileset, so a second family needs only: its ground tiles in free FG4 tile positions (VRAM has no
// free tile space past FG4: 0x2000..0x3FFF are the BG1/BG2 tilemaps, S7), a palette row, and Map16 numbers that point
// there. A family's Map16 is the base piece's own tile words with the FG4 tiles 0x180..0x19F moved +0x40 and row 2
// swapped for the family row (OwBiomeMap16Words, from Lm_GetMap16RomAddr). Custom number =
// 0x200 + (piece & 0xFF); 0x03F (fill) and 0x13F share 0x23F, which is fine: 0x13F is a pipe and is never ground.
// Looks only: nothing here changes what the simulation reads except the number ranges the collision hook accepts.
static int BiomeEnv(const char *name, int def) {
  const char *s = getenv(name);
  return s ? atoi(s) : def;
}

bool OwBiomeGfx(void) {
  static int on = -1;
  if (on < 0)
    on = getenv("SMW_OW_BIOMEGFX") != NULL;
  return on && g_ow.active;
}

int OwBiomePalRow(void) {
  static int row = -1;
  if (row < 0)
    row = BiomeEnv("SMW_OW_BIOMEROW", 3) & 7;
  return row;
}

static bool BiomeIsGround(uint16_t m) { return m == 0x03F || m == 0x100 || (m >= 0x145 && m <= 0x14F); }

uint16_t OwBiomeBase(uint16_t m) {
  if (m < 0x200 || m >= 0x300)
    return m;
  return (m & 0xFF) == 0x3F ? 0x03F : 0x100 | (m & 0xFF);
}

// The Map16 for window column x: the cave family from column BIOMECOL (default 40) on.
static uint16_t BiomeAt(int x, uint16_t m) {
  static int col = -1;
  if (col < 0)
    col = BiomeEnv("SMW_OW_BIOMECOL", 40);
  return OwBiomeGfx() && x >= col && BiomeIsGround(m) ? 0x200 + (m & 0xFF) : m;
}

const uint16_t *OwBiomeMap16Words(uint16_t m) {
  static uint16_t ring[8][4];
  static int n;
  uint16_t *w = ring[n++ & 7];
  const uint16_t *base = Lm_GetMap16RomAddr(OwBiomeBase(m));
  for (int i = 0; i < 4; i++) {
    uint16_t t = base[i], tile = t & 0x3FF;
    if (tile >= 0x180 && tile < 0x1A0) {  // Core pieces only; the slopes (0x1A0+) are not copied in the prototype.
      t = (t & 0xE000) | (tile + 0x40);
      t |= (base[i] >> 10 & 7) == 2 ? OwBiomePalRow() << 10 : base[i] & 0x1C00;
    }
    w[i] = t;
  }
  return w;
}

// Called after the level's graphics upload: the cave's FG4 file (GFX 1A) is decompressed into the unused VRAM at 0x4000
// (BG3's character area; the old contents are put back), and its core ground tiles 0x180..0x19F are copied to 0x1C0..0x1DF.
void OwBiomeGfxUpload(void) {
  if (!OwBiomeGfx())
    return;
  uint16_t *v = RtlGetVramAddr(), save[0x800];
  memcpy(save, v + 0x4000, sizeof(save));
  UploadGraphicsFiles_UploadGFXFile(0x4000, 0x1A, 5);
  memcpy(v + 0x1C00, v + 0x4000, 32 * 16 * sizeof(uint16_t));
  memcpy(v + 0x4000, save, sizeof(save));
}

// Called after the level palette load with the cave's foreground palette (6 colors, entries 2..7 of its row 2).
void OwBiomeGfxPalette(const uint16_t *cave_fg_row2) {
  if (OwBiomeGfx())
    memcpy(&palettes_palette_mirror[OwBiomePalRow() * 16 + 2], cave_fg_row2, 6 * sizeof(uint16_t));
}

uint16_t OwAutotileMap16(uint8_t t, uint8_t n) {
  switch (OwAutotile(n)) {
  case kPieceFill: return kMap16PieceFill;
  case kPieceTop:
  case kPieceSingle: return kMap16PieceTop;
  case kPieceTopLeft: return kMap16PieceTopLeft;
  case kPieceTopRight: return kMap16PieceTopRight;
  case kPieceLeft:
  case kPieceBottomLeft: return kMap16PieceLeft;
  case kPieceRight:
  case kPieceBottomRight: return kMap16PieceRight;
  case kPieceInnerTopLeft: return kMap16PieceInnerTopLeft;
  case kPieceInnerTopRight: return kMap16PieceInnerTopRight;
  case kPieceBottom: return kMap16PieceBottom;
  default: return OwTileToMap16(t);  // Unreachable; keeps -Werror quiet.
  }
}

// True if window (x, y) is a tile that joins the ground up (grass, dirt, or outside the window: no edge at the boundary).
static bool OwJoins(int x, int y) {
  if (x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return true;
  int o = TableOffset(x, y);
  uint8_t t = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  return t == kOwGrass || t == kOwDirt;
}

// The look of the ground tile at window (x, y) from the table's neighbours: the piece for grass and dirt, stone and
// air pass through unchanged (so a caller can write the result into the table without touching them).
uint16_t OwAutotileAt(int x, int y) {
  int o = TableOffset(x, y);
  uint8_t t = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  if (t != kOwGrass && t != kOwDirt)
    return OwTileToMap16(t);
  uint8_t n = OwJoins(x, y - 1) ? kNbN : 0;
  n |= OwJoins(x + 1, y - 1) ? kNbNE : 0;
  n |= OwJoins(x + 1, y) ? kNbE : 0;
  n |= OwJoins(x + 1, y + 1) ? kNbSE : 0;
  n |= OwJoins(x, y + 1) ? kNbS : 0;
  n |= OwJoins(x - 1, y + 1) ? kNbSW : 0;
  n |= OwJoins(x - 1, y) ? kNbW : 0;
  n |= OwJoins(x - 1, y - 1) ? kNbNW : 0;
  return OwAutotileMap16(t, n);
}

// Writes the pieces for (x, y) and its 8 neighbours into the level table (looks only; the store keeps the tile ids).
// True if any entry changed: the caller redraws them.
bool OwRetileAround(int x, int y) {
  bool changed = false;
  for (int dy = -1; dy <= 1; dy++)
    for (int dx = -1; dx <= 1; dx++) {
      int xx = x + dx, yy = y + dy;
      if (xx < 0 || xx >= kOwWindowW || yy < 0 || yy >= kOwWindowH)
        continue;
      uint16_t m = BiomeAt(xx, OwAutotileAt(xx, yy));
      int o = TableOffset(xx, yy);
      if ((blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8) != m) {
        blocks_map16_table_lo[o] = m & 0xff;
        blocks_map16_table_hi[o] = m >> 8;
        changed = true;
      }
    }
  return changed;
}

void OwLoadWindow(int x0) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  g_ow.window_x0 = x0;
  OwStoreLoad(&g_ow.edits, g_ow.seed, x0, win);
  // Write the tiles first (OwAutotileAt reads its neighbours from the table), then re-pick the ground pieces.
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++) {
      uint16_t m = OwTileToMap16(win[y][x]);
      int o = TableOffset(x, y);
      blocks_map16_table_lo[o] = m & 0xff;
      blocks_map16_table_hi[o] = m >> 8;
    }
  // Ticket 046: grass and dirt get the piece for their neighbours; stone and air keep their own look.
  for (int x = 0; x < kOwWindowW; x++)
    for (int y = 0; y < kOwWindowH; y++)
      if (win[y][x] == kOwGrass || win[y][x] == kOwDirt) {
        uint16_t m = BiomeAt(x, OwAutotileAt(x, y));
        int o = TableOffset(x, y);
        blocks_map16_table_lo[o] = m & 0xff;
        blocks_map16_table_hi[o] = m >> 8;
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
