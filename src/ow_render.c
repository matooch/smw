// Open-world BG1 extension. Clear per-draw lookup tables and revalidate composed cells even on rollback replays.
#include "ow_render.h"
#include "ow_hud.h"
#include "ow_panes.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_boss_back.h"
#include "ow_haunt_game.h"
#include "ow_pocket_draw.h"
#include "ow_scene_draw.h"
#include "ow_terrain_render.h"
#include "ow_fort_draw.h"
#include "ow_gen2.h"
#include "ow_world.h"
#include "ow_rng.h"
#include "ow_clock.h"
#include "snes/ppu.h"
#include "common_cpu_infra.h"
#include "funcs.h"
#include "variables.h"

#include "ow_plants.h"
#include "assets/art/crops.inc"
#include "assets/art/plants.inc"

// Bucket by world column once per draw. Runs are at most eight pixels and never cross a tile.
static int plot_head[64], plot_next[kFarmMax];

static bool FarmRun(bool passable, int wx, int wy, int n, uint16_t *colors) {
  int tx = wx >> 4, ty = wy >> 4;
  for (int i = plot_head[tx & 63]; i >= 0; i = plot_next[i]) {
    const OwPlot *p = &g_ow.farm.plots[i];
    int dy = p->y - ty;
    if (p->x != tx || dy < 0 || dy > 2 || (dy && !passable))
      continue;
    int y = wy & 15, shift = 0;
    const uint8_t *row;
    if (!dy) {
      if (y >= 8) return false;
      row = (p->flags & kWet ? kCropWet : kCropDry)[y];
    } else {
      int stage = OwCropStage(p, g_ow.clock);
      if (!stage) continue;
      int height = dy * 16 - y;
      row = kCropStages[p->seed][stage - 1][32 - height];
      // Move the crown one pixel either way, leaving the stem anchored.
      static const int sway[] = {0, 1, 0, -1};
      if (stage == 3 && height > 5)
        shift = sway[(g_ow.clock / 24) & 3];
    }
    bool painted = false;
    for (int j = 0; j < n; j++) {
      int x = (wx & 15) + j - shift;
      int ink = (unsigned)x < 16 ? row[x] : 0;
      if (!dy && (p->flags & kCompost) && kCropCompost[y][x])
        ink = kCropCompost[y][x];
      if (ink) {
        colors[j] = kCropColors[ink];
        painted = true;
      }
    }
    if (painted) return true;
  }
  return false;
}

// The blend field samples the same few cells many times per pixel. Memoize material reads for this draw only.
static struct { int x, y, id, biome, plant, wall, rim, rock, sides, slope; bool wood, passable; OwFortLook fort; const OwHaunt *haunt; } cells[32][64];
static const OwHaunt *haunts[kHauntSeen];
static int nhaunts;

// Air runs have no pack pixels. Cache their surface boundary per column for this draw.
static struct { int x, row; } surface[64];
static bool cache_enabled;

// True when a hole in the cell shows a cave wall, not the sky: more than 2 rows below the surface of that column
// (ticket 118). The wall is OwPocketBackdrop; rows outside the window are included, as in 104.
static bool Cave(int tx, int ty) {
  int i = tx & 63;
  if (!cache_enabled || !surface[i].row || surface[i].x != tx) {
    surface[i].x = tx;
    surface[i].row = OwSurface2(g_ow.seed, tx);
  }
  return ty - surface[i].row > 2;
}

static bool Closes(int x, int y) {
  return OwWallAt(&g_ow.edits, x, y) || !OwPassable(OwTileAt(x, y - g_ow.window_y0)) || OwTileAt(x, y - g_ow.window_y0) == kOwBackWall;
}

static int DrawTile(int x, int y) {
  int i = y & 31, j = x & 63;
  if (!cells[i][j].id || cells[i][j].x != x || cells[i][j].y != y) {
    cells[i][j].x = x;
    cells[i][j].y = y;
    int tile = OwTileAt(x, y - g_ow.window_y0);
    cells[i][j].slope = tile == kMatGrass || tile == kMatSand ? OwSlopeAt(x, y) : 0;
    cells[i][j].plant = OwFoliage(tile) ? OwPlantAt(g_ow.seed, x, y, tile) : -1;
    cells[i][j].passable = OwPassable(tile);
    cells[i][j].wall = OwWallAt(&g_ow.edits, x, y);
    cells[i][j].rim = !cells[i][j].wall ? 0 : !Closes(x - 1, y) | !Closes(x + 1, y) << 1 | !Closes(x, y - 1) << 2 | !Closes(x, y + 1) << 3;
    // Render only (ticket 144): the rock, ledges and stalks of an underground biome have its look.
    cells[i][j].haunt = NULL;
    for (int k = 0; k < nhaunts; k++) {
      const OwHaunt *h = haunts[k];
      if (x >= h->x + h->west - 1 && x <= h->x + h->east + 1 && y >= h->y + h->up - 1 && y <= h->y + h->down + 1) cells[i][j].haunt = h;
    }
    int depth;
    cells[i][j].biome = OwDeepBiomeAt(g_ow.seed, x, y, &depth);
    // The stump over a stronghold and its shaft are a hollow root: bark, and wood behind.
    cells[i][j].wood = (tile == kMatPlank || tile == kMatBackWall || tile == kMatLedge) && OwFortShaft(g_ow.seed, x, y);
    if (cells[i][j].wood) {
      cells[i][j].biome = kBiomeIdRootHollow;
      tile = tile == kMatPlank ? kMatDirt : tile == kMatBackWall ? kMatAir : tile;
    }
    cells[i][j].id = 1 + (cells[i][j].biome == kBiomeIdCount ? OwSceneLook(g_ow.seed, x, tile) : OwPocketLook(cells[i][j].biome, tile));
    if (tile == kMatPipe && OwPipeAt(&g_ow.wells, x, y) >= 0)
      cells[i][j].id = 1 + kMatPipe + 256 * (kStyleCount + 1);  // Looks the same everywhere, and like no other pipe.
    // Ticket 225: behind a hole in ordinary rock is that rock, and the wall is shaded beside what is solid.
    cells[i][j].rock = cells[i][j].sides = 0;
    if (cells[i][j].biome == kBiomeIdCount && Cave(x, y)) {
      cells[i][j].rock = OwBackRock(g_ow.seed, x, y);
      cells[i][j].sides = !OwPassable(OwTileAt(x - 1, y - g_ow.window_y0)) | !OwPassable(OwTileAt(x + 1, y - g_ow.window_y0)) << 1 |
                          !OwPassable(OwTileAt(x, y - 1 - g_ow.window_y0)) << 2 | !OwPassable(OwTileAt(x, y + 1 - g_ow.window_y0)) << 3;
    }
    OwFortLookAt(x, y, &cells[i][j].fort);
    if (cells[i][j].fort.art && tile != kOwTorch)
      cells[i][j].id = 1 + kOwAir;  // Castle stone looks like the walls; a part stands out against them.
  }
  return cells[i][j].id - 1;
}

// The wall of a cave in ordinary rock, at a world pixel of a cell with a rock. Three pixels beside something solid are
// one tone darker.
static uint16_t RockWall(int rock, int sides, int wx, int wy) {
  int sx, sy;
  OwRockEdge(wx, wy, &sx, &sy);
  if (sx >> 4 != wx >> 4 || sy >> 4 != wy >> 4) {
    DrawTile(sx >> 4, sy >> 4);
    int other = cells[(sy >> 4) & 31][(sx >> 4) & 63].rock;
    if (other) rock = other;
  }
  uint16_t c = OwRockBackdrop(rock, wx, wy);
  int x = wx & 15, y = wy & 15;
  if ((sides & 1 && x < 3) || (sides & 2 && x > 12) || (sides & 4 && y < 3) || (sides & 8 && y > 12))
    c = 0x8000 | (c >> 1 & 0x3def) + (c >> 2 & 0x1ce7);  // 3/4 of each channel.
  return c;
}

static int Material(int x, int y) {
  int tile = DrawTile(x, y);
  return tile == kOwTorch ? kOwAir : tile;  // Transparent to terrain blending.
}

// In front of a wall of its own, furniture doesn't carry on the boards beside it.
static int Unboarded(int x, int y) {
  int tile = DrawTile(x, y);
  return tile == kMatBackWall ? kMatAir : tile;
}

// Terrain runs stay within one tile. Fill only its transparent pixels, before
// the generic cave wall, leaving gates, pickups and player-built walls intact.
static bool DenRun(int x, int y, int n, uint16_t *colors) {
  for (int j = 0; j < kOwBossSlots; j++) {
    const OwBoss *b = &g_ow.bosses[j];
    if (b->kind != kOwBossBramblebrow) continue;
    const OwArena *a = &b->arena;
    if ((x >> 4) < a->x0 || (x >> 4) > a->x1 || (y >> 4) >= a->floor || (y >> 4) < a->floor - a->height) continue;
    int u = x - a->x0 * 16, h = a->floor * 16 - y;
    for (int i = 0; i < n; ++i)
      if (!colors[i]) colors[i] = RootBack(u + i, h);
    return true;
  }
  return false;
}

static bool TerrainRun(int screen_x, int scroll, int y, int n, uint16_t *colors, bool *in_front) {
  int camera_x = (int16_t)mirror_current_layer1_xpos;
  int x = camera_x + ((scroll - camera_x + 256) & 511) - 256 + screen_x;
  // Unwrap about the middle of the view so both 112-line margins fit in the same 512-row period.
  int center = (int16_t)mirror_current_layer1_ypos + 112;
  y = center + ((y - center + 256) & 511) - 256;
  int wx = x + 16 * g_ow.window_x0, wy = y + 16 * g_ow.window_y0;
  bool inside = x >= 0 && x < 16 * kOwWindowW && y >= 0 && y < 16 * kOwWindowH;
  int id = Material(wx >> 4, wy >> 4);
  bool torch = DrawTile(wx >> 4, wy >> 4) == kOwTorch;
  OwFortLook part = cells[(wy >> 4) & 31][(wx >> 4) & 63].fort;
  if (part.art && !torch) {
    for (int i = 0; i < n; i++)
      colors[i] = OwFortPixel(part, wx + i, wy, g_ow.clock);
    *in_front = false;
    return true;
  }
  int plant = cells[(wy >> 4) & 31][(wx >> 4) & 63].plant;
  bool wild = plant >= 0 && plant != kWildBush;
  if (wild) {
    // Wild power-ups: the ripe mushroom crop, or the icon of a flower.
    for (int i = 0; i < n; i++)
      colors[i] = plant > kWildMushroom ? OwItemIconColor(OwPlantDrop(plant), (wx + i) & 15, (wy - 1) & 15) :
                  kCropColors[(plant == kWildMushroom ? kCropStages[123][2][16 + (wy & 15)] : kWildPixels[plant][wy & 15])[(wx + i) & 15]];
  }
  int wall = cells[(wy >> 4) & 31][(wx >> 4) & 63].wall;
  bool drawn = (!torch && (OwSceneDrawRun(Material, wx, wy, n, colors, wild) || wild ||
                           OwPocketDrawRun(Material, wx, wy, n, g_ow.clock, colors))) ||
               OwTerrainRenderRun(wall && cells[(wy >> 4) & 31][(wx >> 4) & 63].passable ? Unboarded : DrawTile, wx, wy, n, g_ow.clock, colors);
  int slope = cells[(wy >> 4) & 31][(wx >> 4) & 63].slope;
  if (drawn && slope && (id == kMatGrass || id == kMatSand))
    OwTerrainSlopeRun(id, slope, wx, wy, n, colors);
  bool cave = (drawn || !id) && (cells[(wy >> 4) & 31][(wx >> 4) & 63].wood || part.art || Cave(wx >> 4, wy >> 4));
  if (!drawn)
    memset(colors, 0, n * sizeof(*colors));  // Air beyond the table must not wrap to a native tile.
  wall = drawn || !id ? wall : 0;
  if (wall) OwWallRender(wall, cells[(wy >> 4) & 31][(wx >> 4) & 63].rim, wx, wy, n, colors);
  if (!id && DenRun(wx, wy, n, colors))
    drawn = true;
  else if (cave) {
    OwBiomeId biome = cells[(wy >> 4) & 31][(wx >> 4) & 63].biome;
    int rock = part.number || part.art ? 0 : cells[(wy >> 4) & 31][(wx >> 4) & 63].rock;
    int sides = cells[(wy >> 4) & 31][(wx >> 4) & 63].sides;
    for (int i = 0; i < n; ++i)
      if (!colors[i])
        colors[i] = part.number ? OwFortBackdrop(part, wx + i, wy, g_ow.clock) :
                    rock ? RockWall(rock, sides, wx + i, wy) : OwPocketBackdrop(biome, wx + i, wy);
  }
  if (FarmRun(cells[(wy >> 4) & 31][(wx >> 4) & 63].passable, wx, wy, n, colors)) {
    *in_front = false;
    return true;
  }
  if (!drawn && !cave && !wall && inside)
    return false;  // Leave native objects to the wide foreground renderer.
  const OwHaunt *haunt = cells[(wy >> 4) & 31][(wx >> 4) & 63].haunt;
  if (haunt) OwHauntRun(haunt, wx, wy, n, OwDoor(id), torch, g_ow.clock, colors);
  *in_front = false;
  if (inside && !OwPassable(id) && id < kMatWater) {
    int o = (x >> 8) * 0x1b0 + (y & ~15) + ((x >> 4) & 15);
    uint16_t block = blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8;
    const uint16_t *words = Lm_GetMap16RomAddr(block);
    *in_front = (words[((x & 8) >> 2) | ((y & 8) >> 3)] & 0x2000) != 0;
  }
  return true;
}

int g_ow_view_dx, g_ow_view_dy, g_ow_view_margin;

// The night sky of Star World: nearly black, with small coloured stars that twinkle. It moves at an eighth of the
// camera's speed. The stars hang on the world, so they never repeat.
static void SkyRun(int left, int right, int y, uint32_t *rgb) {
  static const uint32_t ink[] = {0xf8f8f8, 0xf8f8f8, 0xf8e070, 0x78d8f8, 0xf898c0, 0x98a0f8};
  enum { kCell = 16 };
  int camera_x = (int16_t)mirror_current_layer1_xpos, camera_y = (int16_t)mirror_current_layer1_ypos;
  int row = ((y - camera_y + 256) & 511) - 256;  // From the top of the view; the margins too.
  int wx = left - g_ow_view_dx + ((camera_x + g_ow_view_dx + 16 * g_ow.window_x0) >> 3);
  int wy = row - g_ow_view_dy + ((camera_y + g_ow_view_dy + 16 * g_ow.window_y0) >> 3);
  int n = right - left;
  for (int i = 0; i < n; i++) rgb[i] = 0x080818;
  int cy = wy >> 4;
  for (int cx = wx >> 4; cx * kCell < wx + n; cx++) {
    uint32_t h = OwHash3(0x57a25, cx, cy);
    if (h & 4) continue;
    int sx = cx * kCell + 2 + (h >> 3) % (kCell - 4) - wx, dy = abs(cy * kCell + 2 + (int)((h >> 9) % (kCell - 4)) - wy);
    int size = (h >> 15 & 15) == 0 ? 2 : (h >> 15 & 15) < 5 ? 1 : 0;
    int beat = ((g_ow.clock >> 3) + (h >> 19)) & 31;  // Now and then it dims, or its rays go in.
    if (beat < 4 && size) size--;
    if (dy > size) continue;
    uint32_t c = ink[(h >> 24) % 6];
    if (beat < 4 || size == 0) c = c >> 1 & 0x7f7f7f;
    for (int dx = dy ? 0 : -size; dx <= (dy ? 0 : size); dx++)
      if ((unsigned)(sx + dx) < (unsigned)n) rgb[sx + dx] = abs(dx) + dy == 2 ? c >> 1 & 0x7f7f7f : c;
  }
}

bool OwRenderConfigure(Ppu *ppu) {
  ppu->extTerrainRun = NULL;
  ppu->extSky = NULL;
  ppu->extBackdrop = NULL;
  if (g_ow.active && g_ow.arena && ppu->drawStatusBar) {
    switch (g_ow.bosses[g_ow.arena - 1].kind) {
    case kOwBossIggy: ppu->extBackdrop = SporeBack; break;
    case kOwBossLarry: ppu->extBackdrop = GateBack; break;
    case kOwBossLemmy: ppu->extBackdrop = CloudBack; break;
    case kOwBossWendy: ppu->extBackdrop = MagmaBack; break;
    case kOwBossBowser: ppu->extBackdrop = RoofBack; break;
    }
  }
  if (!OwWorldOn() || !ppu->drawStatusBar)
    return false;
  const char *setting = getenv("SMW_OW_TERRAIN");
  if ((setting && !strcmp(setting, "0")) || !OwTerrainRenderReady())
    return false;
  cache_enabled = OwTerrainBeginDraw(DrawTile);
  memset(surface, 0, sizeof(surface));
  memset(cells, 0, sizeof(cells));
  nhaunts = OwHauntsSeen(g_ow.window_x0 + ((int16_t)mirror_current_layer1_xpos + 128) / 16, haunts);
  memset(plot_head, -1, sizeof(plot_head));
  for (int i = 0; i < kFarmMax; i++) {
    const OwPlot *p = &g_ow.farm.plots[i];
    if (!p->flags) continue;
    int bucket = p->x & 63;
    plot_next[i] = plot_head[bucket];
    plot_head[bucket] = i;
  }
  ppu->hScroll[1] = (ppu->hScroll[1] + OwViewScroll((int16_t)mirror_current_layer1_xpos, g_ow_view_dx, flag_layer2_horiz_scroll_level_setting, false)) & 0x3ff;
  int top = (ppu->vScroll[1] ^ 0x200) - 0x200 + g_ow_view_dy + OwViewScroll((int16_t)mirror_current_layer1_ypos, g_ow_view_dy, flag_layer2_vert_scroll_level_setting, true);
  if (top < g_ow_view_margin)  // So high up that the backdrop would come round to its blank rows: it stays at its top.
    top = g_ow_view_margin;
  ppu->vScroll[1] = (top - g_ow_view_dy) & 0x3ff;
  ppu->extTerrainRun = TerrainRun;
  ppu->skyWeight = OwStarlight(g_ow.clock);
  if (ppu->skyWeight) ppu->extSky = SkyRun;
  ppu->fullWorldForeground = true;
  return true;
}
