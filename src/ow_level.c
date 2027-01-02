// Open-world level fill (ticket 005).
// Tile table index of column x, row y in a horizontal level: (x >> 4) * 0x1B0 + y * 16 + (x & 15), added to
//   blocks_map16_table_lo (low bytes) / blocks_map16_table_hi (high bytes). 0x1B0 = 27 rows * 16 columns per screen.
//   The stock (non-Lunar-Magic) game uses this fixed layout; L1_Screen_Lo/Hi are only filled for LM ROMs.
#include "ow_level.h"
#include "ow_slope.h"
#include "ow_arena.h"
#include "ow_family.h"
#include "ow_family_gfx.h"
#include "ow_autotile.h"
#include "ow_gen2.h"
#include "ow_items.h"
#include "ow_mode.h"
#include "ow_chasm.h"
#include "ow_rebase.h"
#include "ow_rebasey.h"
#include "ow_saveio.h"
#include "ow_store.h"
#include "ow_tint.h"
#include "ow_zones.h"
#include "ow_world.h"
#include "ow_village.h"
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
// (0x1E6, 0x1F0, 0x1EB and the level's 0x03F fill are not solid: Mario falls through them.) See ow_level.h for the
// piece numbers.
//
// Ticket 046: grass and dirt do not use their registry numbers; they draw with SMW's own ground pieces, picked from
// their neighbours by OwAutotileAt. Outside the window counts as joined, so no edge appears at the window boundary.

// The Map16 a grass or dirt tile draws with from its neighbour bits (outside the window joins).
uint16_t OwAutotileMap16(uint8_t t, uint8_t neighbours);
uint16_t OwBeyondMap16(int wx, int y);  // Ticket 104 (render side): the look Map16 of the world tile outside the window.

// Village solids use 0x134..135, passable props 0x60..66. The extended renderer supplies their art.
// Blocks without a map16 yet place as nothing (ticket 036): they read as the blank tile.
uint16_t OwTileToMap16(uint8_t t) {
  if (OwFoliage(t)) return 0x67 + t - kOwTuft;
  // Ticket 144: the liquids use SMW's own deep water and lava surface numbers, so its collision code swims in them. Not
  // 5, the lava that kills. The ledge becomes the page-1 ledge 0x100 in the collision hook (lm.c).
  if (t == kOwWater) return 2;
  if (t == kOwLava) return 4;
  if (t == kOwLedge) return 0x6f;  // 0x6a..0x6e are the torch and items.
  if (t >= kMatHillTop && t <= kMatLeaf) return 0x70 + t - kMatHillTop;
  if (t == kMatPipe) return 0x15f;
  if (t == kOwCoin) return 0x2b;  // SMW's own coin.
  if (t == kMatSpikes) return 0x7b;
  if (t == kOwPlank || t == kOwRoof) return 0x134 + t - kOwPlank;
  if (t >= kOwBackWall && t <= kOwCap) return 0x60 + t - kOwBackWall;
  switch (t) {
  case kMatCastleStone: return 0x168;
  case kOwCoinBlock: return 0x124;
  case kOwUsedBlock: return 0x132;
  case kOwGrass: return kMap16PieceSingle;
  case kOwDirt: return kMap16PieceFill;
  default: {
    uint16_t m = OwItem(t)->map16;
    return m ? m : kMap16Blank;
  }
  }
}

// Reverse of OwTileToMap16 for the level table: the top, top-left, top-right and single pieces read as grass, the other
// ground pieces as dirt (a block whose cover is dug away then reads as grass, like Minecraft's grass spread). Any
// other registry block reads from its map16; anything else, the blank tile included, reads as air.
uint8_t OwMap16ToTile(uint16_t m) {
  if (g_ow.arena) return m >= 0x111 && m <= 0x16d ? kMatCastleStone : kOwAir;  // A boss room: walls that nothing breaks.
  if (m == 2) return kOwWater;
  if (m == 4) return kOwLava;
  if (m == 0x6f) return kOwLedge;
  if (m >= 0x70 && m <= 0x77) return kMatHillTop + m - 0x70;
  if (m == 0x15f) return kMatPipe;
  if (m == 0x2b) return kOwCoin;
  if (m == 0x7b) return kMatSpikes;
  if (m >= 0x67 && m <= 0x69) return kOwTuft + m - 0x67;
  if (m == 0x134 || m == 0x135) return kOwPlank + m - 0x134;
  if (m >= 0x60 && m <= 0x66) return kOwBackWall + m - 0x60;
  m = OwBiomeBase(m);
  switch (m) {
  case 0x168: return kMatCastleStone;
  case 0x124: return kOwCoinBlock;
  case 0x152:  // Invisible solid during the bounce. A save mid-bounce must keep the spent block.
  case 0x132: return kOwUsedBlock;
  case kMap16PieceTop:  // Also the single: kMap16PieceSingle is this number.
  case kMap16PieceTopLeft:
  case kMap16PieceTopRight: return kOwGrass;
  case kMap16PieceFill:
  case kMap16PieceLeft:  // Also the bottom-left: kMap16PieceBottomLeft is this number.
  case kMap16PieceRight:  // Also the bottom-right: kMap16PieceBottomRight is this number.
  case kMap16PieceInnerTopLeft:
  case kMap16PieceInnerTopRight:
  case kMap16PieceBottom: return kOwDirt;
  default:
    for (int t = 1; m && t <= kOwItemIdMax; t++)  // m == 0 is no tile (registry rows without a map16 hold 0).
      if (OwItem(t)->map16 == m)
        return t;
    return kOwAir;
  }
}

// ROM-bound, so no unit test can reach it: the self-check asks once that every tile with a Map16 reads back as itself.
void OwLevelCheck(void) {
  int bad = 0;
  for (int t = 0; t < kMatEnd; t++) {
    uint16_t m = OwTileToMap16(t);
    if (m != kMap16Blank && t != kOwItemPipe && OwMap16ToTile(m) != t)  // The pipe item places kMatPipe cells.
      printf("ow map16 tile %d reads back as %d (map16 %x)\n", t, OwMap16ToTile(m), m), bad++;
  }
  printf("ow map16 check: %d of %d tiles differ\n", bad, kMatEnd), fflush(stdout);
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
  return on && OwWorldOn();
}

int OwBiomePalRow(void) { return OwFamily(1)->row; }  // The cave family's row (ow_family.c, ticket 058).

uint16_t OwBiomeBase(uint16_t m) {
  int f;
  uint16_t piece;
  return OwFamilyPiece(m, &f, &piece) ? piece : m;
}

// The Map16 for window column x: the cave family from column BIOMECOL (default 40) on.
static uint16_t BiomeAt(int x, uint16_t m) {
  static int col = -1;
  if (col < 0)
    col = BiomeEnv("SMW_OW_BIOMECOL", 40);
  return OwBiomeGfx() && x >= col ? OwFamilyMap16(BiomeEnv("SMW_OW_BIOMEFAM", 1), m) : m;  // FAM: debug, 1 cave or 2 third.
}

const uint16_t *OwBiomeMap16Words(uint16_t m) {
  static uint16_t ring[8][4];
  static int n;
  uint16_t *w = ring[n++ & 7], piece;
  int f;
  if (!OwFamilyPiece(m, &f, &piece))
    return Lm_GetMap16RomAddr(m);
  OwFamilyWords(f, Lm_GetMap16RomAddr(piece), w);
  return w;
}

// Called after the level's graphics upload (ticket 060): the families' tiles (ow_family_gfx.c) go to their FG4 slots. The
// palette rows go to CGRAM only, from OwFamilyGfxApplyCgram, never into the g_ram mirror.
void OwBiomeGfxUpload(void) {
  if (OwBiomeGfx())
    memcpy(RtlGetVramAddr() + kOwFamilyGfxFirstTile * 16, OwFamilyGfxTiles(), kOwFamilyGfxTiles * 16 * sizeof(uint16_t));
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
  if (x >= 0 && x < kOwWindowW && (y < 0 || y >= kOwWindowH)) {  // Ticket 103: above and below the window, the world.
    uint8_t t = OwWorldTile(&g_ow.edits, g_ow.seed, g_ow.window_x0 + x, g_ow.window_y0 + y);
    return t == kOwGrass || t == kOwDirt;
  }
  if (x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return true;
  int o = TableOffset(x, y);
  uint8_t t = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  return t == kOwGrass || t == kOwDirt;
}

// Ticket 102: like OwJoins, but any solid joins (not only grass and dirt). Used for the row above: a dirt tile under
// snow, sand or clay must not draw (and then read back as) a grass top, which would store an edit for every such column.
static bool OwCovered(int x, int y) {
  if (x >= 0 && x < kOwWindowW && (y < 0 || y >= kOwWindowH))  // Ticket 103: above and below the window, the world.
    return !OwPassable(OwWorldTile(&g_ow.edits, g_ow.seed, g_ow.window_x0 + x, g_ow.window_y0 + y));
  if (x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return true;
  int o = TableOffset(x, y);
  return !OwPassable(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8));
}

// The look of the ground tile at window (x, y) from the table's neighbours: the piece for grass and dirt, stone and
// air pass through unchanged (so a caller can write the result into the table without touching them).
uint16_t OwAutotileAt(int x, int y) {
  int o = TableOffset(x, y);
  uint8_t t = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  if (t != kOwGrass && t != kOwDirt)
    return OwTileToMap16(t);
  uint8_t n = OwCovered(x, y - 1) ? kNbN : 0;
  n |= OwCovered(x + 1, y - 1) ? kNbNE : 0;
  n |= OwJoins(x + 1, y) ? kNbE : 0;
  n |= OwJoins(x + 1, y + 1) ? kNbSE : 0;
  n |= OwJoins(x, y + 1) ? kNbS : 0;
  n |= OwJoins(x - 1, y + 1) ? kNbSW : 0;
  n |= OwJoins(x - 1, y) ? kNbW : 0;
  n |= OwCovered(x - 1, y - 1) ? kNbNW : 0;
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
  if (g_ow_stats.enabled) g_ow_stats.windows++;
  static uint8_t win[kOwWindowH][kOwWindowW];
  g_ow.window_x0 = x0;
  OwStoreLoad(&g_ow.edits, g_ow.seed, x0, g_ow.window_y0, win);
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
  if (getenv("SMW_OW_WORLDCHECK")) {  // Ticket 102: the table, read back as tiles, against the world (generation plus stored edits).
    int bad = 0;
    for (int x = 0; x < kOwWindowW; x++)
      for (int y = 0; y < kOwWindowH; y++) {
        int o = TableOffset(x, y);
        bad += OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8) != OwWorldTile(&g_ow.edits, g_ow.seed, x0 + x, g_ow.window_y0 + y);
      }
    printf("ow world check: window x0 %d y0 %d: %d of %d tiles differ from the world\n", x0, g_ow.window_y0, bad, kOwWindowW * kOwWindowH);
    fflush(stdout);
  }
  // The window is 32 screens wide; let collision and the camera use all of it.
  misc_screens_in_lvl = 32;
  camera_last_screen_horiz = 32;

  // Relative to each loaded window. Only replace air, never a saved used block.
  const char *block = getenv("SMW_OW_COINBLOCK");
  int x, y;
  char extra;
  if (block && sscanf(block, "%d,%d%c", &x, &y, &extra) == 2 &&
      (unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH && win[y][x] == kOwAir) {
    int o = TableOffset(x, y);
    blocks_map16_table_lo[o] = 0x24;  // Map16 0x124: single-coin ? block.
    blocks_map16_table_hi[o] = 1;
  }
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
  OwStoreFlush(&g_ow.edits, g_ow.seed, g_ow.window_x0, g_ow.window_y0, win);  // Journalled: a rollback undoes it.
  return true;
}

uint32_t OwWindowPending(OwPend *out) {
  static uint8_t win[kOwWindowH][kOwWindowW];
  TableToWindow(win);
  return OwStoreDiff(&g_ow.edits, g_ow.seed, g_ow.window_x0, g_ow.window_y0, win, out);
}

// True if window column c has a solid tile on window row r with air above it. Read from the world, not the table: the
// spawn runs inside the level load, before the table is filled.
static bool StandsOn(int c, int r) {
  int x = g_ow.window_x0 + c, y0 = g_ow.window_y0;
  return r >= 1 && r < kOwWindowH && !OwPassable(OwWorldTile(&g_ow.edits, g_ow.seed, x, y0 + r)) &&
         OwPassable(OwWorldTile(&g_ow.edits, g_ow.seed, x, y0 + r - 1));
}

// The window row Mario stands on in column c: the generated surface if the window shows it (and it is not a shaft or a
// cave mouth), else the first floor from the top of the window; -1 if the column has none.
static int SpawnRow(int c) {
  if (OwChasmOpen(g_ow.seed, g_ow.window_x0 + c)) return -1;  // Ticket 241.
  int r = OwSurface2(g_ow.seed, g_ow.window_x0 + c) - g_ow.window_y0;
  if (StandsOn(c, r))
    return r;
  for (r = 1; r < kOwWindowH; r++)
    if (StandsOn(c, r))
      return r;
  return -1;
}

void OwSpawnPlayer(void) {
  uint16_t x, y;
  if (OwArenaSpawn(&x, &y) || OwSaveSpawn(&x, &y)) {  // Back from a boss room, or a loaded save (inside OwBoot only).
    player_xpos = x, player_ypos = y;
    return;
  }
  int start = g_ow.spawn_x - g_ow.window_x0;
  if (OwBossTestSpawn(&x, &y)) {
    player_xpos = x, player_ypos = y;
    return;
  }
  if (getenv("SMW_OW_FINDBIOME") || getenv("SMW_OW_FINDFORT")) {
    player_xpos = start * 16;
    player_ypos = 16 * 16 - 32;
    return;
  }
  if (g_ow.window_y0 > 180) {
    OwVillage v = OwOutpostAt(g_ow.seed, g_ow.spawn_x);
    if (v.count && v.floor == g_ow.window_y0 + 16 && StandsOn(start, 16)) {
      player_xpos = start * 16;
      player_ypos = 16 * 16 - 32;
      return;
    }
  }
  int c = start, r = -1;  // Skip shafts and cave mouths.
  for (; c < start + 64 && r < 0; c++)
    r = SpawnRow(c);
  c--;
  player_xpos = (r < 0 ? 16 : c) * 16;
  player_ypos = (r < 0 ? kOwSpawnRowFallback : r) * 16 - 32;  // Small Mario's ypos is 32 above his feet.
}

// Torches and lamps are edits only. Avoid generating chunks just to scan for lights.
uint8_t OwLightAt(int wx, int y) {
  int x = wx - g_ow.window_x0;
  if (g_ow.arena) return 0;
  if ((unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH) {
    int o = TableOffset(x, y);
    int m = blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8;
    return m == OwItem(kOwTorch)->map16 ? kOwTorch : m == OwItem(kMatLamp)->map16 ? kMatLamp : 0;
  }
  uint8_t tile;
  if (!OwStoreFind(&g_ow.edits, wx, g_ow.window_y0 + y, &tile)) return 0;
  return tile == kOwTorch || tile == kMatLamp ? tile : 0;
}

int OwGhostLight(int x, int y) {
  int most = 0;
  for (int slot = 0; slot < (g_simultaneous_coop ? OwZoneSlots() : 1); slot++) {
    int radius = OwWears(&g_ow.inv[slot], kOwItemGhostLamp) ? kOwLampRadius : OwWears(&g_ow.inv[slot], kOwItemLantern) ? kOwLanternRadius : 0;
    if (radius) {
      int dx = x - (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) - 8, dy = y - (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) - 20;
      most = IntMax(most, OwLightFalloff(dx, dy, 16 * radius));
    }
  }
  return most;
}

bool OwTorchAt(int wx, int y) {
  return OwLightAt(wx, y) == kOwTorch;
}

// The tile at world column wx, window row y (world row y + window_y0): from the level table inside the window, else
// the world (generation plus the stored edits).
uint8_t OwTileAt(int wx, int y) {
  int x = wx - g_ow.window_x0;
  if (g_ow.arena && (unsigned)x < 16 && OwArenaTilts()) return OwArenaPlatform(x * 16 + 8, y * 16 + 8) ? kMatCastleStone : kOwAir;
  if (x >= 0 && x < kOwWindowW && y >= 0 && y < kOwWindowH) {
    int o = TableOffset(x, y);
    return OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  }
  return OwWorldTile(&g_ow.edits, g_ow.seed, wx, y + g_ow.window_y0);
}

bool OwSlopesWanted(void) {
  return (g_ow.rules2 & kOwSlopes) != 0;
}

// Probe the live material grid, including unflushed edits. Nothing to invalidate
// on a dig, a window shift or a rollback. Only cut an exposed high corner.
bool OwSlopesEnabled(void) {
  return OwSlopesWanted() && OwWorldOn();
}

int OwSlopeAt(int x, int y) {
  if (!OwSlopesEnabled()) return 0;
  int row = y - g_ow.window_y0;
  int t = OwTileAt(x, row);
  if ((t != kMatGrass && t != kMatSand) || OwTileAt(x, row - 1) != kMatAir) return 0;
  int d = OwSlopeShape(t, kMatAir, OwTileAt(x, row + 1), OwTileAt(x - 1, row), OwTileAt(x + 1, row),
                       OwTileAt(x - 1, row + 1), OwTileAt(x + 1, row + 1));
  if (!d || OwSurface2(g_ow.seed, x) != y || OwSurface2(g_ow.seed, x - d) != y ||
      OwSurface2(g_ow.seed, x + d) != y + 1) return 0;
  // The live grid catches placed props, including beds, doors, signs, chests
  // and pipes. Generated lots and separate wall/plot layers need their own checks.
  int sx, sy;
  if (!OwInWorld(x - 1) || !OwInWorld(x + 1) || OwVillageAt(g_ow.seed, x).count ||
      OwFortShaft(g_ow.seed, x, y) || OwFortAt(g_ow.seed, x, y, &sx, &sy) ||
      OwFortHouseAt(g_ow.seed, x, y, &sx, &sy)) return 0;
  for (int j = -1; j <= 1; j++)
    for (int i = -1; i <= 1; i++) {
      int tile = OwTileAt(x + i, row + j);
      if (OwCraftedBlock(tile) || tile == kMatPipe || tile != OwGenTile(g_ow.seed, x + i, y + j) ||
          OwWallAt(&g_ow.edits, x + i, y + j) || OwPlotAt(&g_ow.farm, x + i, y + j)) return 0;
    }
  return d;
}

// Ticket 104 (draws the world beyond the window): the tile id at a world position, for the render side. Above world
// row 0 is air (the sky); below row 511 no view reaches (the camera clamps there), so it reads air too.
static uint8_t OwBeyondTile(int wx, int y) {
  if (y < 0 || y >= kOwWorldRows)
    return kOwAir;
  return OwWorldTile(&g_ow.edits, g_ow.seed, wx, y);
}

// The look Map16 of one tile outside the window, from the world (generation plus stored edits), never from the table
// or the VRAM. Grass and dirt pick the piece their neighbours say, by the window's own rule (the cover bits read any
// solid, the join bits read grass or dirt, like OwAutotileAt); stone and every other tile pass through as their own
// Map16. Air draws nothing, so the backdrop shows. A two-entry cache keyed by tile position and 16 px row (the
// callback asks for the same tile every other pixel of a row): render-side only, nothing is stored, and a stale
// entry is never read because the key is checked.
uint16_t OwBeyondMap16(int wx, int y) {
  enum { kRowCacheN = 2 };
  static int row_wx[kRowCacheN], row_y[kRowCacheN], row_map16[kRowCacheN];
  static int row_next;
  for (int i = 0; i < kRowCacheN; i++)
    if (row_wx[i] == wx && row_y[i] == y >> 4)
      return (uint16_t)row_map16[i];
  uint8_t centre = OwBeyondTile(wx, y);
  uint16_t m;
  if (centre != kOwGrass && centre != kOwDirt) {
    m = OwTileToMap16(centre);
  } else {
    // The 3x3 tile neighbours, from the world: NW..SW reading order.
    uint8_t nw = OwBeyondTile(wx - 16, y - 16), n = OwBeyondTile(wx, y - 16), ne = OwBeyondTile(wx + 16, y - 16);
    uint8_t w = OwBeyondTile(wx - 16, y), e = OwBeyondTile(wx + 16, y);
    uint8_t sw = OwBeyondTile(wx - 16, y + 16), s = OwBeyondTile(wx, y + 16), se = OwBeyondTile(wx + 16, y + 16);
    uint8_t nb = 0;  // Cover bits: any solid. Join bits: grass or dirt only (OwCovered / OwJoins, ticket 103).
    nb |= !OwPassable(n) ? kNbN : 0;
    nb |= !OwPassable(ne) ? kNbNE : 0;
    nb |= e == kOwGrass || e == kOwDirt ? kNbE : 0;
    nb |= se == kOwGrass || se == kOwDirt ? kNbSE : 0;
    nb |= s == kOwGrass || s == kOwDirt ? kNbS : 0;
    nb |= sw == kOwGrass || sw == kOwDirt ? kNbSW : 0;
    nb |= w == kOwGrass || w == kOwDirt ? kNbW : 0;
    nb |= !OwPassable(nw) ? kNbNW : 0;
    m = OwAutotileMap16(centre, nb);
  }
  row_wx[row_next] = wx, row_y[row_next] = y >> 4, row_map16[row_next] = m;
  row_next = (row_next + 1) % kRowCacheN;
  return m;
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

// Ticket 103: moves the window up or down by kOwRebaseRows or fewer when a player is near its top or bottom. The table is
// not periodic, so the window is regenerated at the new world row (after the edits are flushed) and not moved; every Y
// position moves by the same rows, so the screen shows the same tiles in the same place. Layer 1's VRAM holds the old
// table's tiles, so the tilemaps are redrawn from the new table (the camera is unchanged on screen).
// Moves the window n rows down (n < 0: up); false if the edits do not fit the store (nothing changed).
static bool OwMoveWindowY(int n) {
  if (!OwFlushWindow())
    return false;
  if (getenv("SMW_OW_LOG")) {
    printf("ow rebase y: frame %u y0 %d -> %d\n", (unsigned)snes_frame_counter, g_ow.window_y0, g_ow.window_y0 + n);
    fflush(stdout);
  }
  g_ow.window_y0 += n;
  OwLoadWindow(g_ow.window_x0);
  OwShiftWorldY(-n);
  for (int p = 0; p < kOwPlayers; p++)
    g_ow.mine_y[p] -= n;  // The tile being mined is a table row; a mine that left the table is cancelled by the aim check.
  uint8 dirs[2] = { camera_layer1_scrolling_direction, camera_layer2_scrolling_direction };
  uint8 screen = blocks_screen_to_place_current_object;
  InitializeLevelLayer1And2Tilemaps();  // The level load's own redraw: every column around the camera, from the table.
  camera_layer1_scrolling_direction = dirs[0], camera_layer2_scrolling_direction = dirs[1];
  blocks_screen_to_place_current_object = screen;
  return true;
}

static void OwRebaseStepY(void) {
  if (g_ow.respawn_who) {  // A respawn at the surface (OwRespawn): move the window there, then stand the player on it.
    int p = g_ow.respawn_who - 1, n = (int)g_ow.respawn_y0 - (int)g_ow.window_y0;
    g_ow.respawn_who = 0;
    if (!n || OwMoveWindowY(n))
      *(uint16 *)SmwPlayerCtxByte(p, &player_ypos) = g_ow.respawn_ypos;
    return;
  }
  int lo = 0x7fff, hi = -0x8000;
  for (int p = 0; p < (g_simultaneous_coop ? g_simultaneous_players : 1); p++) {
    if (g_ow_zones && !SmwCoopSlotActive(p))  // Zones: a player who left for another zone is not here.
      continue;
    int row = ((int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 16) >> 4;
    lo = lo < row ? lo : row;
    hi = hi > row ? hi : row;
  }
  int n = OwRebaseRows(g_ow.window_y0, lo, hi);
  if (n)
    OwMoveWindowY(n);
  else if (getenv("SMW_OW_LOG") && g_ow.clock % 240 == 0 && (hi >= kOwRebaseDown || lo < kOwRebaseUp) && g_ow.window_y0 > 0 && g_ow.window_y0 < kOwWorldRows - kOwWindowH) {
    printf("ow rebase y: held, players on rows %d..%d, y0 %d\n", lo, hi, g_ow.window_y0);  // Spread too far apart for one window.
    fflush(stdout);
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
    if (g_ow_zones && !SmwCoopSlotActive(p))  // Zones: a player who left for another zone is not here.
      continue;
    int col = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) >> 4;
    lo = lo < col ? lo : col;
    hi = hi > col ? hi : col;
  }
  int d = OwRebaseDir(g_ow.window_x0, lo, hi);
  if (!d || !OwFlushWindow()) {
    if (!d)
      OwRebaseStepY();
    return;
  }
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
