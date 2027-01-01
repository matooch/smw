// Open-world digging (ticket 008) and breaking over time (ticket 037). Includes game headers, so the
// Makefile keeps it out of the unit tests.
//
// Frame order: OwAimLatch (frame start) -> OwPlayerInput -> OwPlayerEdit, which runs after
// GameMode14_InLevel_HandlePlayerState. Player 0's OwPlayerInput is in the NMI poll at the end of the frame before.
#include <stdio.h>
#include <stdlib.h>
#include "ow_edit.h"
#include "ow_plants.h"
#include "ow_rng.h"
#include "ow_folk_game.h"
#include "ow_enemy.h"
#include "ow_spawn.h"
#include "ow_fort_game.h"
#include "ow_aim.h"
#include "ow_inv.h"
#include "ow_plan_game.h"
#include "ow_items.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_world.h"
#include "ow_zones.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"

// Writes map16 into the level table at window (x, y) and queues its VRAM redraw the way a dig or place does:
// GenerateTile kind 2 (sub_C077) writes the blank tile into the table and queues a stripe; for a solid we patch the
// table back and rewrite the four Map16 words of that stripe. Off screen: no stripe is queued, the table write still
// happens and there is nothing to redraw.
static void OwSetTileAt(int x, int y, uint16_t map16) {
  int o = (x >> 4) * 0x1b0 + y * 16 + (x & 15);
  uint16 sx = blocks_xpos, sy = blocks_ypos, queued = stripe_image_upload;
  uint8 sk = blocks_map16_to_generate, sl = misc_current_layer_being_processed;
  blocks_xpos = x * 16;
  blocks_ypos = y * 16;
  blocks_map16_to_generate = 2;
  misc_current_layer_being_processed = 0;
  GenerateTile();
  blocks_xpos = sx;
  blocks_ypos = sy;
  blocks_map16_to_generate = sk;
  misc_current_layer_being_processed = sl;
  blocks_map16_table_lo[o] = map16 & 0xff;
  blocks_map16_table_hi[o] = map16 >> 8;
  if (stripe_image_upload != queued) {
    const uint16 *rp = Lm_GetMap16RomAddr(map16);
    uint8 *s = stripe_image_upload_data + queued;
    *(uint16 *)(s + 4) = rp[0];
    *(uint16 *)(s + 12) = rp[1];
    *(uint16 *)(s + 6) = rp[2];
    *(uint16 *)(s + 14) = rp[3];
  }
}

bool OwApplyTile(int x, int y, uint16_t map16) {
  if ((map16 != kMap16Blank && OwTileToMap16(OwMap16ToTile(map16)) != map16) || x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
    return false;
  if (OwTileAt(g_ow.window_x0 + x, y) == kMatCastleStone) return false;
  OwSetTileAt(x, y, map16);
  OwZonesNoteEdit(g_ow.window_x0 + x, g_ow.window_y0 + y, OwMap16ToTile(map16));
  // Ticket 046: after the tile changed, re-pick the pieces of the 3x3 around it. Looks only: the edit store keeps the
  // tile ids (OwRetileAround writes the table, which the rollback snapshot covers). The changed neighbours are redrawn
  // the same way the edited tile was.
  OwRetileAround(x, y);
  for (int dy = -1; dy <= 1; dy++)
    for (int dx = -1; dx <= 1; dx++) {
      int xx = x + dx, yy = y + dy;
      if ((dx || dy) && xx >= 0 && xx < kOwWindowW && yy >= 0 && yy < kOwWindowH) {
        int o = (xx >> 4) * 0x1b0 + yy * 16 + (xx & 15);
        uint16_t m = blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8;
        if (OwMap16ToTile(m) == kOwGrass || OwMap16ToTile(m) == kOwDirt)
          OwSetTileAt(xx, yy, m);
      }
    }
  return true;
}

// Like OwTileAt, use world columns and window-relative rows across rebases.
static bool TorchSupport(int wx, int y) {
  return OwWallAt(&g_ow.edits, wx, g_ow.window_y0 + y) ||
         OwTorchSupported(OwTileAt(wx - 1, y), OwTileAt(wx + 1, y),
                          OwTileAt(wx, y - 1), OwTileAt(wx, y + 1));
}

// What shows when the tile at (x, y) goes: the hill it stood in front of, else air.
static uint8_t Behind(int wx, int y) {
  uint8_t up = OwTileAt(wx, y - 1), left = OwTileAt(wx - 1, y);
  if (g_ow.window_y0 + y >= OwSurface2(g_ow.seed, wx)) return kOwAir;
  if (OwHillTop(up)) return up + kMatHill - kMatHillTop;
  if (OwHillBody(up)) return up;
  return OwHillBody(left) && OwTileAt(wx + 1, y) == left ? left : kOwAir;
}

// A blast or a detached torch can cross the edge of the live table.
static bool ClearTile(int x, int y) {
  int wx = g_ow.window_x0 + x, wy = g_ow.window_y0 + y;
  uint8_t tile = Behind(wx, y);
  if ((unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH)
    return OwApplyTile(x, y, OwTileToMap16(tile));
  OwStoreSet(&g_ow.edits, wx, wy, OwGenTile(g_ow.seed, wx, wy) == tile ? kOwNoEdit : tile);
  return true;
}

static void DetachTorches(int player, int x, int y) {
  static const int dx[] = {0, -1, 1, 0, 0}, dy[] = {0, 0, 0, -1, 1};  // The cell itself: its wall may be what went.
  for (int i = 0; i < 5; i++) {
    int col = g_ow.window_x0 + x + dx[i], row = y + dy[i];
    if (!OwTorchAt(col, row) || TorchSupport(col, row)) continue;
    // As with other blocks, mining returns the drop and explosions do not.
    if (ClearTile(x + dx[i], row) && player >= 0)
      OwInvAdd(&g_ow.inv[player], kOwItemTorch);
  }
}

static uint8_t LiveTile(int wx, int wy) {
  return OwTileAt(wx, wy - g_ow.window_y0);
}

static void FellTile(int player, int wx, int wy, int tile) {
  int x = wx - g_ow.window_x0, y = wy - g_ow.window_y0;
  if (!ClearTile(x, y)) return;
  DetachTorches(player, x, y);
  if (player >= 0 && OwItem(OwMineAs(tile))->max_stack)
    OwInvAdd(&g_ow.inv[player], OwMineAs(tile));
}

// A travel pipe goes as a whole.
static bool BreakPipe(int i) {
  OwPipe at = g_ow.wells.pipe[i];
  OwPipeDrop(&g_ow.wells, i);
  for (int k = 0; k < 4; k++)
    ClearTile(at.x + (k & 1) - g_ow.window_x0, at.y + (k >> 1) - g_ow.window_y0);
  return true;
}

// Ticket 227: water into what was opened. Rows outside the world, protected ground and houses read as bedrock.
static int FlowTile(int wx, int wy) {
  if (wy < 0 || wy >= kOwWorldRows || OwIsNoBuild(wx, wy)) return kMatBedrock;
  OwVillage v = wy > 200 ? OwOutpostAt(g_ow.seed, wx) : OwVillageAt(g_ow.seed, wx);
  for (int i = 0; i < v.count; i++)
    if (wx >= v.houses[i].left && wx <= v.houses[i].right && wy >= v.houses[i].top && wy <= v.floor) return kMatBedrock;
  int x = wx - g_ow.window_x0, y = wy - g_ow.window_y0;
  return (unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH ? OwTileAt(wx, y) : OwWorldTile(&g_ow.edits, g_ow.seed, wx, wy);
}

static bool FlowFill(int wx, int wy) {
  int x = wx - g_ow.window_x0, y = wy - g_ow.window_y0;
  if (!OwFlowEmpty(FlowTile(wx, wy))) return false;
  if ((unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH) return OwApplyTile(x, y, OwTileToMap16(kMatWater));
  OwStoreSet(&g_ow.edits, wx, wy, OwGenTile(g_ow.seed, wx, wy) == kMatWater ? kOwNoEdit : kMatWater);
  return true;
}

static void FlowHarden(int wx, int wy) {
  int x = wx - g_ow.window_x0, y = wy - g_ow.window_y0;
  if ((unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH) OwApplyTile(x, y, OwTileToMap16(kMatStone));
  else OwStoreSet(&g_ow.edits, wx, wy, OwGenTile(g_ow.seed, wx, wy) == kMatStone ? kOwNoEdit : kMatStone);
}

static const OwFlowWorld kFlowWorld = {FlowTile, FlowFill, FlowHarden};

static void FlowOpen(int wx, int wy) {
  int count = g_ow.flow.count;
  if (g_ow.arena) return;
  OwFlowOpen(&g_ow.flow, &kFlowWorld, wx, wy);
  if (g_ow.flow.count > count && getenv("SMW_OW_LOG")) {
    const OwFlowCell *c = &g_ow.flow.cell[(g_ow.flow.head + count) % kFlowQueue];
    printf("ow flow open at %d,%d level %d\n", wx, wy, g_ow.flow.opening[c->opening].level), fflush(stdout);
  }
}

void OwFlowFrame(void) {
  if (!OwPrimaryZone() || g_ow.arena) return;
  for (int i = 0; i < 2; i++) OwFlowStep(&g_ow.flow, &kFlowWorld);
}

static bool BreakTile(int player, int x, int y) {
  int wx = g_ow.window_x0 + x, wy = g_ow.window_y0 + y;
  int pipe = OwPipeAt(&g_ow.wells, wx, wy);
  if (pipe >= 0) return player >= 0 && BreakPipe(pipe);  // Raiders and bombs can't cut a way home.
  uint8_t tile = OwTileAt(wx, y);
  int town = tile == kMatBanner ? OwTownAt(&g_ow.towns, wx) : -1;
  if (town >= 0 && player < 0) return false;
  if (!ClearTile(x, y)) return false;
  if (tile == kOwBed) {
    for (int p = 0; p < kOwPlayers; p++)
      if (g_ow.beds.valid[p] && g_ow.beds.x[p] == wx && g_ow.beds.y[p] == wy + 1)
        g_ow.beds.valid[p] = g_ow.sleeping[p] = 0;
  }
  if (town >= 0) OwTownDrop(&g_ow.towns, town, &g_ow.folks);
  OwUproot(&g_ow.farm, wx, wy);
  OwFellCrown(g_ow.seed, wx, wy, tile, LiveTile, FellTile, player);
  if (tile == kOwChest)
    OwChestMine(&g_ow.chests, player < 0 ? NULL : &g_ow.inv[player],
                player < 0 ? NULL : &g_ow.coins[player], g_ow.seed, wx, wy);
  DetachTorches(player, x, y);
  FlowOpen(wx, wy);
  return true;
}

bool OwSetTile(int x, int y, uint16_t map16) {
  if ((unsigned)x >= kOwWindowW || (unsigned)y >= kOwWindowH) return false;
  return map16 == kMap16Blank ? BreakTile(-1, x, y) : OwApplyTile(x, y, map16);
}

// Every living player's body (bubbled, absent and dying players are skipped), not only the placer's: the others' positions sit in their saved contexts.
// A foot or a hand over the tile beside the player is moved back into their own, which always has room for them.
static int StepClear(int x, int tx) {
  int col = (x + 8) >> 4;
  if (tx == col + 1 && x + 13 >= tx * 16) return tx * 16 - 14;
  if (tx == col - 1 && x + 2 < tx * 16 + 16) return tx * 16 + 14;
  return x;
}

static bool BodyInTile(int tx, int ty, int stepping) {
  for (int p = 0; p < (g_simultaneous_coop ? g_simultaneous_players : 1); p++) {
    if (!SmwCoopPlayerAlive(p) || *SmwPlayerCtxByte(p, &player_current_state) == 9) continue;
    int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos);
    int y = *(uint16 *)SmwPlayerCtxByte(p, &player_ypos);
    bool riding = *SmwPlayerCtxByte(p, &player_riding_yoshi_flag);
    if (p == stepping) x = StepClear(x, tx);
    if (OwBodyOverlapsTile(x, y + (riding ? 16 : 0), *SmwPlayerCtxByte(p, &player_current_power_up) || riding, tx, ty))
      return true;
  }
  return false;
}

// SMW_OW_LOG=1 (ticket 037): one line per mine start/break/cancel.
static bool OwMineLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// Tile (tx, ty) in window columns, or -1 when the aim is not inside the world.
static int AimTile(int tx, int ty) {
  if (!OwDigAllowed(g_ow.window_x0, tx, ty))
    return -1;
  return (tx >> 4) * 0x1b0 + ty * 16 + (tx & 15);
}

// True when the aim tile is solid (anything but the blank tile 0x25 and what a placed block replaces).
static bool AimSolid(int o) {
  return o >= 0 && (blocks_map16_table_lo[o] != 0x25 || blocks_map16_table_hi[o] != 0) &&
         !OwAirLike(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8));
}

static uint8_t AimedTile(int o) { return OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8); }

static bool BlockSupport(int x, int y) {
  int o = AimTile(x, y);
  return AimSolid(o) && !OwTorchAt(g_ow.window_x0 + x, y);
}

// Generated wood walls move to the background when a block is placed.
static bool CanPlaceOver(int item, int o) {
  int tile = AimedTile(o);
  return (tile == kOwBackWall && item != kOwItemPipe) ||
         (OwFoliage(tile) && (item == kOwItemPipe || OwStationOf(item)));
}

int OwPipeSpot(int tx, int ty) {
  for (int left = tx; left >= tx - 1; left--) {
    bool fits = true;
    for (int y = ty - 2; y <= ty + 1 && fits; y++)
      for (int x = left - 1; x <= left + 2 && fits; x++) {
        int o = AimTile(x, y);
        if (x < left || x > left + 1 || y == ty - 2)
          fits = o >= 0 && OwTileAt(g_ow.window_x0 + x, y) != kMatPipe;  // Two in a row would look like one.
        else if (y == ty + 1)
          fits = AimSolid(o) && (!OwPassable(AimedTile(o)) || OwOneWay(AimedTile(o))) && AimedTile(o) != kMatPipe;
        else
          fits = o >= 0 && (!AimSolid(o) || CanPlaceOver(kOwItemPipe, o)) && !BodyInTile(x, y, -1) && !OwIsNoBuild(g_ow.window_x0 + x, g_ow.window_y0 + y) &&
                 !OwPlotAt(&g_ow.farm, g_ow.window_x0 + x, g_ow.window_y0 + y + 1);
      }
    if (fits) return left;
  }
  return -1;
}

bool OwPlaceSupported(int x, int y, uint8_t item) {
  if (item == kOwItemPipe) return OwPipeSpot(x, y) >= 0;
  if (item == kOwItemTorch) return TorchSupport(g_ow.window_x0 + x, y);
  if (item == kMatBanner)
    return AimSolid(AimTile(x, y + 1)) && !OwPassable(AimedTile(AimTile(x, y + 1))) &&
           !OwTownRefusal(&g_ow.towns, g_ow.seed, g_ow.window_x0 + x, g_ow.window_y0 + y);
  return OwTileAt(g_ow.window_x0 + x, y) == kOwBackWall ||
         OwWallAt(&g_ow.edits, g_ow.window_x0 + x, g_ow.window_y0 + y) ||
         OwHasSolidNeighbour(BlockSupport(x - 1, y), BlockSupport(x + 1, y),
                             BlockSupport(x, y - 1), BlockSupport(x, y + 1));
}

// Nothing can be placed in a stronghold but torches, and those not in a part's cell.
static bool OwTorchSpot(int slot, int x, int y) {
  int sx, sy, push, f = OwFortAt(g_ow.seed, x, g_ow.window_y0 + y, &sx, &sy);
  return f && OwInvSelectedItem(&g_ow.inv[slot]) == kOwItemTorch && !OwFortPartAt(&g_ow.forts, f - 1, sx, sy, &push);
}

bool OwEditAllowed(int slot, int tx, int ty) {
  int x = g_ow.window_x0 + tx;
  if (g_ow.arena || OwTileAt(x, ty) == kMatCastleStone) return false;
  if (OwFortWall(x, g_ow.window_y0 + ty)) return OwTorchSpot(slot, x, ty);
  if (OwYoshiEggAt(&g_ow.yoshis, x, g_ow.window_y0 + ty)) return false;
  int town = OwTileAt(x, ty) == kMatBanner ? OwTownAt(&g_ow.towns, x) : -1;
  if (town >= 0 && g_ow.towns.site[town].founder != (uint32_t)OwZonePlayer(slot)) return false;  // Only its founder ends a town.
  OwVillage v = g_ow.window_y0 + ty > 200 ? OwOutpostAt(g_ow.seed, x) : OwVillageAt(g_ow.seed, x);
  return OwCanBuild(&g_ow.claims, OwZonePlayer(slot), &v, x, g_ow.window_y0 + ty);
}

bool OwWallFits(int p, int tx, int ty) {
  int x = g_ow.window_x0 + tx, y = g_ow.window_y0 + ty;
  if (!OwItemWall(OwInvSelectedItem(&g_ow.inv[p])) || AimTile(tx, ty) < 0 || !OwEditAllowed(p, tx, ty) || OwIsNoBuild(x, y) ||
      OwWallAt(&g_ow.edits, x, y) || OwTileAt(x, ty) == kOwBackWall) return false;
  for (int i = 0; i < 5; i++) {
    int nx = tx + (i == 1) - (i == 2), ny = ty + (i == 3) - (i == 4);
    if (BlockSupport(nx, ny) || OwWallAt(&g_ow.edits, g_ow.window_x0 + nx, g_ow.window_y0 + ny)) return true;
  }
  return false;
}

// With an enemy about, a hammer is a weapon.
static bool EnemyNear(int p) {
  int x = *(uint16 *)SmwPlayerCtxByte(p, &player_xpos), y = *(uint16 *)SmwPlayerCtxByte(p, &player_ypos);
  for (int k = 0; k < 12; k++)
    if (spr_current_status[k] == 8 && OwEnemyBySprite(spr_spriteid[k]) &&
        abs((int16)(spr_xpos_lo[k] | spr_xpos_hi[k] << 8) - (int16)x) < 160 && abs((int16)(spr_ypos_lo[k] | spr_ypos_hi[k] << 8) - (int16)y) < 112)
      return true;
  return false;
}

bool OwWallComesOff(int p, int tx, int ty) {
  uint8_t item = OwInvSelectedItem(&g_ow.inv[p]);
  int o = AimTile(tx, ty);
  return o >= 0 && OwWallAt(&g_ow.edits, g_ow.window_x0 + tx, g_ow.window_y0 + ty) && OwPassable(AimedTile(o)) &&
         (OwItemWall(item) || (item == kOwItemHammer && !EnemyNear(p))) && OwEditAllowed(p, tx, ty);
}

static bool TakeWall(int p, int tx, int ty) {
  if (!OwWallComesOff(p, tx, ty)) return false;
  int x = g_ow.window_x0 + tx, y = g_ow.window_y0 + ty;
  if (g_ow.dig_cooldown[p] || !OwInvAdd(&g_ow.inv[p], OwWallAt(&g_ow.edits, x, y))) return true;  // A full pack leaves it up.
  OwWallSet(&g_ow.edits, x, y, 0);
  g_ow.dig_cooldown[p] = kOwDigCooldownFrames;
  DetachTorches(p, tx, ty);
  if (OwMineLog())
    printf("ow wall taken f%u p%d at %d,%d\n", g_ow.clock, p, x, y), fflush(stdout);
  return true;
}

static bool AimBlocks(int tx, int ty) { return !OwPassable(OwTileAt(g_ow.window_x0 + tx, ty)); }

// On the belt, for plain blocks: BALANCE 6.
static bool Trowel(int p) {
  const OwInv *v = &g_ow.inv[p];
  uint8_t item = OwInvSelectedItem(v);
  bool has = false;
  for (int i = 0; i < kOwHotbar; i++) has |= v->item[i] == kOwItemTrowel && v->count[i];
  return has && OwItemIsBlock(item) && !OwStationOf(item) && item != kOwItemTorch && item != kOwItemPipe && item != kOwChest && item != kMatBanner;
}

bool OwPlayerTarget(int p, int *tx, int *ty) {
  const OwActs *a = &g_ow.acts[p];
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos), y = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos);
  if (!a->aimed) {
    uint8_t hold = *SmwPlayerCtxByte(p, &io_controller_hold1);
    OwAimTarget(x, y, *SmwPlayerCtxByte(p, &player_facing_direction) & 1, (hold & 8) != 0, (hold & 4) != 0,
                *SmwPlayerCtxByte(p, &player_current_power_up) != 0, tx, ty);
    return true;
  }
  if (a->aimed == kOwAimStepped) {  // Always there: it is never out of reach or of sight.
    OwAimStepped(x, y, *SmwPlayerCtxByte(p, &player_facing_direction) & 1, a->wx, a->wy, tx, ty);
    OwAimFirst((x + 8) >> 4, (y + 24) >> 4, tx, ty, AimBlocks);  // Ticket 211: the block I can touch, not the one behind it.
    return true;
  }
  int cx, cy;
  OwAimAnchor(x, y, &cx, &cy);
  *tx = a->wx - g_ow.window_x0;
  *ty = a->wy - g_ow.window_y0;
  int dx = *tx - cx, dy = *ty - cy;
  if (!(OwInReach(dx, dy) || (Trowel(p) && dx * dx + dy * dy <= 10 * 11)))
    return false;
  if (OwAimVisible(x + 8, y + 24, *tx, *ty, AimBlocks))
    return true;
  int first, fty;  // Ticket 211: a block in reach hidden behind others: the first solid block on the straight line.
  if (!OwAimHidden(x + 8, y + 24, *tx, *ty, AimBlocks, &first, &fty))
    return false;
  *tx = first, *ty = fty;
  return true;
}

uint8_t OwAimSide(int p) {
  const OwActs *a = &g_ow.acts[p];
  if (a->aimed != kOwAimPointer)
    return 0;
  return (a->wx - g_ow.window_x0) * 16 + 8 < (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 ? 1 : 2;
}

int OwMineFrames(uint8_t tile, uint8_t tool) {
  return OwDigFrames(OwMineAs(tile), tool);
}

// What people made stays: containers, doors, beds, benches, glass, and a field someone tends.
int OwMineCells(int slot, int tx, int ty, int most, int *slowest) {
  const OwInv *v = &g_ow.inv[slot];
  uint8_t item = OwInvSelectedItem(v);
  const OwToolDef *tool = &OwItem(item)->tool;
  int cells = 1 << 4, mid = AimTile(tx, ty);
  *slowest = 0;
  if (mid < 0 || !OwWears(v, kOwItemWideGlove) || (tool->dig_kind != kDigPick && tool->dig_kind != kDigShovel) ||
      OwCraftedBlock(AimedTile(mid)) || AimedTile(mid) == kOwTorch || OwPipeAt(&g_ow.wells, g_ow.window_x0 + tx, g_ow.window_y0 + ty) >= 0)
    return cells;
  for (int i = 0; i < 9; i++) {
    int x = tx + i % 3 - 1, y = ty + i / 3 - 1, o = AimTile(x, y);
    if (i == 4 || !AimSolid(o) || !OwEditAllowed(slot, x, y)) continue;
    uint8_t tile = AimedTile(o);
    int frames = OwMineFrames(tile, item);
    if (frames < 0 || frames > most || frames > OwItem(OwMineAs(tile))->hardness || OwCraftedBlock(tile) || !(OwItem(OwMineAs(tile))->dig_groups & tool->fast_groups) ||
        OwPlotAt(&g_ow.farm, g_ow.window_x0 + x, g_ow.window_y0 + y) || OwPipeAt(&g_ow.wells, g_ow.window_x0 + x, g_ow.window_y0 + y) >= 0) continue;
    cells |= 1 << i, *slowest = IntMax(*slowest, frames);
  }
  return cells;
}

// Ticket 037: break on a solid, diggable block starts the mine. Returns true when it did.
static bool OwMineStart(int player, int tx, int ty) {
  if (player_current_state || g_ow.inv[player].open)
    return false;
  int o = AimTile(tx, ty);
  if (!AimSolid(o))
    return false;  // Air or an unaimable tile.
  uint8_t tile = OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8);
  if (!OwEditAllowed(player, tx, ty)) {
    if (OwMineLog())
      printf("ow mine refused: protected %s tile %d at %d,%d\n", tile == kMatCastleStone ? "castle stone" : "village", tile, g_ow.window_x0 + tx, g_ow.window_y0 + ty);
    return false;
  }
  int frames = OwMineFrames(tile, OwInvSelectedItem(&g_ow.inv[player]));
  int slowest;
  OwMineCells(player, tx, ty, 0xffff, &slowest);
  if (frames >= 0) frames = IntMax(frames, slowest);
  if (frames > 2 && (g_ow.farm.meals[OwZonePlayer(player)].mining || OwWears(&g_ow.inv[player], kOwItemMinerCharm))) frames = (frames * 3 + 3) / 4;
  if (frames < 0)
    return false;  // Undiggable (hardness 0).
  if (tile == kOwTorch && frames <= 2) {  // Not at the end of a sword's swing.
    if (BreakTile(player, tx, ty)) OwInvAdd(&g_ow.inv[player], tile);
    g_ow.mine_left[player] = 0;
    g_ow.dig_cooldown[player] = kOwMineGapFrames;
    return true;
  }
  g_ow.mine_x[player] = g_ow.window_x0 + tx;
  g_ow.mine_y[player] = (uint8)ty;
  g_ow.mine_left[player] = (uint16_t)frames;
  g_ow.mine_total[player] = (uint16_t)frames;
  if (OwMineLog())
    printf("ow mine start p%d x %d tile %d,%d item %d frames %d\n", player, player_xpos, tx, ty, tile, frames), fflush(stdout);
  return true;
}

// Ticket 037: break held and the aim still the same tile: count down. At 0 the tile breaks and the item is added.
// Releasing it, aiming elsewhere, the tile vanishing or a hurt cancel the mine.
static void OwMineContinue(int player, int tx, int ty) {
  int wx = g_ow.window_x0 + tx, wy = ty;
  bool held = g_ow.acts[player].held & kOwActBreak;
  if (!held || player_current_state || g_ow.inv[player].open ||
      wx != (int)g_ow.mine_x[player] || wy != (int)g_ow.mine_y[player]) {
    if (OwMineLog() && !held)
      printf("ow mine cancel p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    g_ow.mine_left[player] = 0;
    return;
  }
  int o = AimTile(tx, ty);
  if (!AimSolid(o) || !OwEditAllowed(player, tx, ty) || OwMineFrames(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8),
                                  OwInvSelectedItem(&g_ow.inv[player])) < 0) {
    if (OwMineLog())
      printf("ow mine cancel p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    g_ow.mine_left[player] = 0;
    return;
  }
  if (--g_ow.mine_left[player])
    return;
  // The 4/3 undoes a meal. Nothing harder that came in between breaks along.
  int slowest, cells = OwMineCells(player, tx, ty, g_ow.mine_total[player] * 4 / 3, &slowest);
  for (int i = 4; i < 13; i++) {  // The one aimed at comes first.
    int x = tx + i % 9 % 3 - 1, y = ty + i % 9 / 3 - 1;
    if (!(cells >> i % 9 & 1) || !AimSolid(o = AimTile(x, y))) continue;
    uint8_t tile = AimedTile(o), drop = OwPipeAt(&g_ow.wells, g_ow.window_x0 + x, g_ow.window_y0 + y) >= 0 ? kOwItemPipe : OwMineAs(tile);
    if (!BreakTile(player, x, y)) continue;
    g_ow.dig_cooldown[player] = kOwMineGapFrames;
    if (OwMineLog())
      printf("ow mine break p%d x %d tile %d,%d item %d\n", player, player_xpos, x, y, tile), fflush(stdout);
    if (OwItem(drop)->max_stack)
      OwInvAdd(&g_ow.inv[player], drop);  // Full: the block is lost.
  }
}

// Preview the same sidestep as placement without moving anyone.
bool OwStationFits(int slot, int x, int y) {
  int o = AimTile(x, y);
  return o >= 0 && (!AimSolid(o) || CanPlaceOver(OwInvSelectedItem(&g_ow.inv[slot]), o)) &&
         !OwPlotAt(&g_ow.farm, g_ow.window_x0 + x, g_ow.window_y0 + y + 1) &&
         !BodyInTile(x, y, g_ow.acts[slot].aimed == kOwAimStepped ? slot : -1);
}

bool OwPlaceTarget(int p, int *tx, int *ty) {
  if (!OwPlayerTarget(p, tx, ty))
    return false;
  uint8_t item = OwInvSelectedItem(&g_ow.inv[p]);
  const OwActs *a = &g_ow.acts[p];
  if (!OwItemIsBlock(item) || OwItemWall(item))
    return true;
  if (!a->aimed) {  // At an edge the tile in front hangs in the air: bridge one lower instead.
    if (!AimSolid(AimTile(*tx, *ty)) && !OwPlaceSupported(*tx, *ty, item) && !(*SmwPlayerCtxByte(p, &io_controller_hold1) & 12) &&
        AimTile(*tx, *ty + 1) >= 0 && !AimSolid(AimTile(*tx, *ty + 1)) && OwPlaceSupported(*tx, *ty + 1, item))
      ++*ty;
  } else if (a->aimed == kOwAimPointer && AimSolid(AimTile(*tx, *ty)) && (a->press & kOwActPlace) && !CanPlaceOver(item, AimTile(*tx, *ty))) {  // On a block: against its near side.
    int px = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8, py = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + 24;
    int dx = *tx * 16 + 8 - px, dy = *ty * 16 + 8 - py, n = IntMax(abs(dx), abs(dy));
    int x = px >> 4, y = py >> 4;
    for (int i = 0; i <= n; i++) {
      int cx = (px + (n ? dx * i / n : 0)) >> 4, cy = (py + (n ? dy * i / n : 0)) >> 4;
      if (AimSolid(AimTile(cx, cy)))
        break;
      x = cx, y = cy;
    }
    *tx = x, *ty = y;
  }
  return true;
}

// Place, once per cooldown while held; a place needs air. Ticket 041: and at least one of the four neighbours solid (a neighbour outside the level
// table, as at the window edges, counts as not solid), so no block floats in mid-air.
static void OwPlace(int player, int tx, int ty) {
  int o = AimTile(tx, ty);
  if (o < 0 || g_ow.dig_cooldown[player]) return;
  OwInv *inv = &g_ow.inv[player];
  if (!OwEditAllowed(player, tx, ty)) {
    if ((g_ow.acts[player].press & kOwActPlace) && OwItemIsBlock(OwInvSelectedItem(inv))) io_sound_ch3 = 42;
    return;
  }
  if (OwItemWall(OwInvSelectedItem(inv))) {
    if (!OwWallFits(player, tx, ty)) return;
    OwWallSet(&g_ow.edits, g_ow.window_x0 + tx, g_ow.window_y0 + ty, OwInvSelectedItem(inv));
    if (OwMineLog())
      printf("ow wall %d f%u p%d at %d,%d\n", OwInvSelectedItem(inv), g_ow.clock, player, g_ow.window_x0 + tx, g_ow.window_y0 + ty), fflush(stdout);
    OwInvTakeSelected(inv);
    g_ow.dig_cooldown[player] = kOwDigCooldownFrames;
    return;
  }
  if ((AimSolid(o) && !CanPlaceOver(OwInvSelectedItem(inv), o)) || !OwItemIsBlock(OwInvSelectedItem(inv)))  // Only blocks place (ticket 029).
    return;
  if (OwPlotAt(&g_ow.farm, g_ow.window_x0 + tx, g_ow.window_y0 + ty + 1)) return;
  if (OwInvSelectedItem(inv) == kOwItemTorch ? OwMaskHas(&g_ow.no_build, g_ow.window_x0 + tx, g_ow.window_y0 + ty)
                                              : OwIsNoBuild(g_ow.window_x0 + tx, g_ow.window_y0 + ty)) {
    if (g_ow.acts[player].press & kOwActPlace) io_sound_ch3 = 42;
    if (OwMineLog() || getenv("SMW_OW_TRACE"))
      printf("ow place refused (no-build) at %d,%d\n", g_ow.window_x0 + tx, g_ow.window_y0 + ty);
    return;
  }
  if (!OwPlaceSupported(tx, ty, OwInvSelectedItem(inv))) {
    if (getenv("SMW_OW_TRACE"))
      printf("ow place refused (no neighbour) p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    return;
  }
  bool step = g_ow.acts[player].aimed == kOwAimStepped;
  if (OwInvSelectedItem(inv) != kOwItemTorch && OwInvSelectedItem(inv) != kMatRope && BodyInTile(tx, ty, step ? player : -1)) {
    if ((g_ow.acts[player].press & kOwActPlace) && OwStationOf(OwInvSelectedItem(inv))) io_sound_ch3 = 42;
    if (getenv("SMW_OW_TRACE"))
      printf("ow place blocked p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
    return;
  }
  if (step) player_xpos = StepClear((int16)player_xpos, tx);
  if (getenv("SMW_OW_TRACE"))
    printf("ow place p%d x %d tile %d,%d\n", player, player_xpos, tx, ty), fflush(stdout);
  if (OwInvSelectedItem(inv) == kOwItemPipe) {
    int left = OwPipeSpot(tx, ty);
    for (int i = 0; i < 4; i++)
      if (!OwEditAllowed(player, left + (i & 1), ty - (i >> 1))) return;
    if (!OwPipeAdd(&g_ow.wells, g_ow.window_x0 + left, g_ow.window_y0 + ty - 1)) return;
    for (int i = 0; i < 4; i++) OwSetTile(left + (i & 1), ty - (i >> 1), OwTileToMap16(kMatPipe));
    OwInvTakeSelected(inv);
    g_ow.dig_cooldown[player] = kOwDigCooldownFrames;
    if (OwMineLog())
      printf("ow pipe built at %d,%d\n", g_ow.window_x0 + left, g_ow.window_y0 + ty - 1), fflush(stdout);
    return;
  }
  bool chest = OwInvSelectedItem(inv) == kOwChest;
  OwChestTable *table = &g_ow.chests.table;
  if (chest && !OwChestPlace(table, g_ow.window_x0 + tx, g_ow.window_y0 + ty)) return;
  bool backing = AimedTile(o) == kOwBackWall;
  if (OwSetTile(tx, ty, OwTileToMap16(OwInvSelectedItem(inv)))) {
    if (backing) OwWallSet(&g_ow.edits, g_ow.window_x0 + tx, g_ow.window_y0 + ty, kOwBackWall);
    if (OwMineLog())
      printf("ow placed at %d,%d\n", g_ow.window_x0 + tx, g_ow.window_y0 + ty);
    if (OwInvSelectedItem(inv) == kMatBanner) {
      if (OwTownAdd(&g_ow.towns, g_ow.window_x0 + tx, g_ow.window_y0 + ty, OwZonePlayer(player)))
        g_ow.towns.site[g_ow.towns.count - 1].day = g_ow.clock / kOwDayFrames;
      io_sound_ch3 = 10;
    }
    OwInvTakeSelected(inv);
    g_ow.dig_cooldown[player] = kOwDigCooldownFrames;
  } else if (chest) {
    table->entries[--table->used] = (OwChest){0};
  }
}

bool OwToolSwingActive(int player) {
  return g_ow.swing[player].left != 0;
}

OwToolRect OwToolHitBox(int player) {
  if (!OwToolSwingActive(player))
    return (OwToolRect){0};
  int x = *(uint16 *)SmwPlayerCtxByte(player, &player_xpos);
  int y = *(uint16 *)SmwPlayerCtxByte(player, &player_ypos);
  int side = g_ow.swing[player].side;
  int right = side ? side == 2 : *SmwPlayerCtxByte(player, &player_facing_direction) & 1;
  int reach = OwItem(g_ow.swing[player].item)->tool.reach;
  int center = y + (*SmwPlayerCtxByte(player, &player_current_power_up) ? 16 : 24);
  return (OwToolRect){right ? x + 14 : x + 2 - reach, center - 8, reach, 16};
}

// Cut a wild plant once. Use the same window and journal path as mining.
static void CutFoliage(int player, OwToolRect box) {
  for (int y = box.y >> 4; y <= (box.y + box.h - 1) >> 4; y++)
    for (int x = box.x >> 4; x <= (box.x + box.w - 1) >> 4; x++) {
      if ((unsigned)x >= kOwWindowW || (unsigned)y >= kOwWindowH)
        continue;
      int wx = g_ow.window_x0 + x;
      int tile = OwTileAt(wx, y);
      if (!OwFoliage(tile) || !OwEditAllowed(player, x, y)) continue;
      int item = OwPlantDrop(OwPlantAt(g_ow.seed, wx, g_ow.window_y0 + y, tile));
      OwInv next = g_ow.inv[player];
      if (!item || !OwInvAdd(&next, item) || (item == 90 && !OwInvAdd(&next, item))) continue;
      if (!OwSetTile(x, y, kMap16Blank)) continue;
      g_ow.inv[player] = next;
      if (OwMineLog())
        printf("ow cut f%u at %d,%d\n", g_ow.clock, wx, g_ow.window_y0 + y);
    }
}

static OwToolRect FlightBox(const OwFlight *f) {
  int x = (int32_t)(f->x - (uint32_t)g_ow.window_x0 * 16);
  return (OwToolRect){x - 5, f->y - g_ow.window_y0 * 16 - 5, 10, 10};
}

static bool ThrowHitsVillager(int player, uint8_t item, OwFlight *f) {
  return OwFolkAttack(player, OwItem(item)->tool.damage, &f->hits, FlightBox(f), f->hits & kOwThrowMeant ? kFolkAnyone : 0);
}

static bool HammerImpact(int player, OwFlight *f, OwToolRect box) {
  if (OwToolAttack(player, kOwItemHammer, &f->hits, box) || ThrowHitsVillager(player, kOwItemHammer, f))
    return true;
  for (int y = box.y >> 4; y <= (box.y + box.h - 1) >> 4; y++)
    for (int x = box.x >> 4; x <= (box.x + box.w - 1) >> 4; x++) {
      if ((unsigned)x >= kOwWindowW || y >= kOwWindowH)
        return true;
      if (y < 0)
        continue;
      int wx = g_ow.window_x0 + x;
      int tile = OwTileAt(wx, y);
      if (OwFoliage(tile) && AimTile(x, y) >= 0 && OwEditAllowed(player, x, y)) {
        CutFoliage(player, (OwToolRect){x * 16, y * 16, 16, 16});
        return true;
      }
      if (OwPassable(tile))
        continue;
      if (AimTile(x, y) >= 0 && OwEditAllowed(player, x, y) && (tile == kOwGrass || tile == kOwDirt || tile == kOwItemGlass)) {
        if (BreakTile(player, x, y) && OwMineLog())
          printf("ow hammer break f%u tile %d at %d,%d\n", g_ow.clock, tile, x, y);
      }
      return true;
    }
  return false;
}

static bool StoneImpact(int player, OwFlight *f) {
  OwToolRect box = FlightBox(f);
  return OwToolAttack(player, kOwItemSlingshot, &f->hits, box) || ThrowHitsVillager(player, kOwItemSlingshot, f) ||
         !OwPassable(OwTileAt(g_ow.window_x0 + ((box.x + 5) >> 4), (box.y + 5) >> 4));
}

static void StepThrows(int player) {
  OwThrows *t = &g_ow.throws[player];
  if (t->sling)
    t->sling--;
  if (t->cooldown)
    t->cooldown--;
  uint32_t x = (uint32_t)g_ow.window_x0 * 16 + player_xpos + 8;
  int y = g_ow.window_y0 * 16 + player_ypos + (player_current_power_up ? 16 : 24);
  int side = OwAimSide(player), dir = (side ? side == 2 : player_facing_direction & 1) ? 1 : -1;
  if (t->pending && !player_current_state) {
    int item = t->pending & 255, meant = t->pending & kOwThrowMeant, tx, ty;
    if (item == kOwItemHammer && OwPlayerTarget(player, &tx, &ty) && TakeWall(player, tx, ty)) {
    } else if (item == kOwItemHammer && !t->cooldown) {
      t->hammer = (OwFlight){x, y, meant, dir, 0};
      t->cooldown = kHammerCooldown;
      io_sound_ch3 = 4;  // A swish: the spin jump's.
    } else if (item == kOwItemBoomerang && !t->boomerang.dir) {
      t->boomerang = (OwFlight){x, y, meant, dir, 0};
      io_sound_ch3 = 4;
    } else if (item == kOwItemSlingshot && !t->sling) {
      if (OwInvCount(&g_ow.inv[player], kMatGravel)) {
        OwInvRemove(&g_ow.inv[player], kMatGravel, 1);
        t->stone = (OwFlight){x, y, meant, dir, 0};
        t->sling = kSlingCooldown;
        io_sound_ch3 = 6;
        if (OwMineLog()) printf("ow sling f%u p%d gravel %d\n", g_ow.clock, player, OwInvCount(&g_ow.inv[player], kMatGravel));
      } else io_sound_ch3 = 42;
    }
  }
  t->pending = 0;
  OwFlight *h = &t->hammer, *b = &t->boomerang;
  if (h->dir) {
    OwHammerStep(h);
    if (h->age >= 64 || HammerImpact(player, h, FlightBox(h)))
      *h = (OwFlight){0};
  }
  if (t->stone.dir && (OwStoneStep(&t->stone) | StoneImpact(player, &t->stone)))
    t->stone = (OwFlight){0};
  if (b->dir) {
    bool caught = OwBoomerangStep(b, x, y);
    OwToolAttack(player, kOwItemBoomerang, &b->hits, FlightBox(b));
    ThrowHitsVillager(player, kOwItemBoomerang, b);
    if (caught) {
      if (OwMineLog())
        printf("ow boomerang caught f%u p%d\n", g_ow.clock, player);
      *b = (OwFlight){0};
    }
  }
}

static int BombPlayers(void) {
  return g_simultaneous_coop ? OwZoneSlots() : 1;
}

// The rack follows its owner between zones. Recheck current claims at detonation.
static bool OwBlastProtected(int slot, int x, int y) {
  return !OwEditAllowed(slot, x - g_ow.window_x0, y - g_ow.window_y0) ||
         OwBlastProtectedTile(OwTileAt(x, y - g_ow.window_y0));
}

// Water to ice and lava to stone, outside strongholds and protected ground, and never around somebody's body.
static void Frost(int slot, const OwBomb *b) {
  int x = b->x - g_ow.window_x0, y = b->y - g_ow.window_y0, sx, sy, cells = 0;
  io_sound_ch1 = 1;
  OwFreezeBlast((OwToolRect){x * 16 - 24, y * 16 - 24, 65, 65});
  OwBossToolHit(slot, kOwItemFrostBomb, x * 16 - 24, y * 16 - 24, 65, 65);
  for (int dy = -2; dy <= 2; dy++)
    for (int dx = -2; dx <= 2; dx++) {
      int wx = b->x + dx, wy = b->y + dy, tile;
      if (!OwInBlast(dx * 16, dy * 16) || (unsigned)wy >= kOwWorldRows || !OwLiquid(tile = OwTileAt(wx, y + dy)) ||
          !OwEditAllowed(slot, x + dx, y + dy) || OwIsNoBuild(wx, wy) || OwFortAt(g_ow.seed, wx, wy, &sx, &sy) ||
          BodyInTile(x + dx, y + dy, -1))
        continue;
      cells += OwSetTile(x + dx, y + dy, OwTileToMap16(tile == kOwLava ? kMatStone : kMatIce));
    }
  if (OwMineLog()) printf("ow frost f%u at %d,%d: %d tiles\n", g_ow.clock, b->x, b->y, cells), fflush(stdout);
}

static void Detonate(int slot, const OwBomb *b) {
  int x = b->x - g_ow.window_x0, y = b->y - g_ow.window_y0;
  if (b->frost) {
    Frost(slot, b);
    return;
  }
  uint16_t hits = 0;
  OwToolAttack(slot, kOwItemBomb, &hits, (OwToolRect){x * 16 - 24, y * 16 - 24, 65, 65});
  OwFolkBlast(slot, x, y, OwItem(kOwItemBomb)->tool.damage);
  for (int dy = -2; dy <= 2; dy++) {
    for (int dx = -2; dx <= 2; dx++) {
      int wx = b->x + dx, wy = b->y + dy;
      if (!OwInBlast(dx * 16, dy * 16) || (unsigned)wy >= kOwWorldRows)
        continue;
      if (OwBlastProtected(slot, wx, wy)) {
        if (OwMineLog() && OwTileAt(wx, y + dy) == kMatCastleStone)
          printf("ow bomb f%u protected castle stone at %d,%d\n", g_ow.clock, wx, wy);
        continue;
      }
      OwUproot(&g_ow.farm, wx, wy + 1);  // Blast reaches the stalk.
      uint8_t tile = OwTileAt(wx, y + dy);
      if (OwPassable(tile) && OwWallAt(&g_ow.edits, wx, wy)) {
        OwWallSet(&g_ow.edits, wx, wy, 0);
        DetachTorches(-1, x + dx, y + dy);
        if (OwMineLog())
          printf("ow bomb f%u broke wall at %d,%d\n", g_ow.clock, wx, wy);
      }
      if (!OwItem(OwMineAs(tile))->hardness)
        continue;
      // No drops. A rebase during the fuse can put cells outside the level table.
      BreakTile(-1, x + dx, y + dy);
      if (OwMineLog() || getenv("SMW_OW_SCRIPT"))
        printf("ow bomb f%u broke tile %d at %d,%d\n", g_ow.clock, tile, wx, wy);
    }
  }
}

void OwStepBombs(void) {
  for (int p = 0; p < BombPlayers(); p++)
    for (int i = 0; i < kBombSlots; i++) {
      OwBomb *b = &g_ow.bombs[p].lit[i];
      if (!b->fuse)
        continue;
      if (--b->fuse == 1)
        Detonate(p, b);
      else if (!b->fuse)
        *b = (OwBomb){0};
    }
}

// Fuse 1 marks this frame's blast until every player context has run.
bool OwBlastHitsPlayer(void) {
  for (int p = 0; p < BombPlayers(); p++)
    for (int i = 0; i < kBombSlots; i++) {
      const OwBomb *b = &g_ow.bombs[p].lit[i];
      if (b->fuse == 1 && !b->frost && OwInBlast(player_xpos - (b->x - g_ow.window_x0) * 16,
                                     player_ypos + (player_current_power_up ? 8 : 16) - (b->y - g_ow.window_y0) * 16))
        return true;
    }
  return false;
}

static void PlaceBomb(int p, int x, int y) {
  int o = AimTile(x, y);
  if (!g_ow.bombs[p].pending || g_ow.dig_cooldown[p] || o < 0 || AimSolid(o))
    return;
  for (int i = 0; i < kBombSlots; i++) {
    OwBomb *b = &g_ow.bombs[p].lit[i];
    if (!b->fuse) {
      *b = (OwBomb){g_ow.window_x0 + x, g_ow.window_y0 + y, kBombFuse + 1, OwInvSelectedItem(&g_ow.inv[p]) == kOwItemFrostBomb};
      OwInvTakeSelected(&g_ow.inv[p]);
      g_ow.dig_cooldown[p] = kOwDigCooldownFrames;
      if (OwMineLog())
        printf("ow bomb f%u lit p%d at %d,%d\n", g_ow.clock, p, b->x, b->y);
      return;
    }
  }
}

// Only a stronghold's parts and journal replay may replace protected stone.
void OwSyncPuzzleTile(int x, int y, uint8_t tile) {
  OwSetTileAt(x, y, OwTileToMap16(tile));
  OwRetileAround(x, y);
}

void OwWriteCastleTile(int wx, int wy, uint8_t tile) {
  int x = wx - g_ow.window_x0, y = wy - g_ow.window_y0, now = OwTileAt(wx, y);
  if (tile != kMatCastleStone && now != kMatCastleStone && now != kMatWater && now != kMatAir) return;  // A torch stays.
  if ((unsigned)x < kOwWindowW && (unsigned)y < kOwWindowH) {
    if (now == tile) return;
    OwSyncPuzzleTile(x, y, tile);
    OwZonesNoteEdit(wx, wy, tile);
  } else {
    OwStoreSet(&g_ow.edits, wx, wy, tile == OwGenTile(g_ow.seed, wx, wy) ? kOwNoEdit : tile);
  }
  if (tile != kMatCastleStone) DetachTorches(-1, x, y);
}

// Heavy boots: Down in the air drops the player, who breaks the soft blocks under both feet. With a block in hand and no
// pointer, Down on the way up is how to build under yourself, so it stays that.
static void Pound(int player) {
  OwInv *v = &g_ow.inv[player];
  if (v->pound && !player_in_air_flag) {
    int tx = player_xpos >> 4, ty = (player_ypos + 32) >> 4;
    io_sound_ch3 = 9;
    for (int x = tx; x <= tx + 1; x++) {
      int o = AimTile(x, ty);
      if (!AimSolid(o) || !OwEditAllowed(player, x, ty)) continue;
      uint8_t tile = OwMineAs(OwMap16ToTile(blocks_map16_table_lo[o] | blocks_map16_table_hi[o] << 8));
      if ((OwItem(tile)->dig_groups & OwItem(kOwItemCopperShovel)->tool.fast_groups) && BreakTile(player, x, ty))
        OwInvAdd(v, tile);
    }
    v->pound = 0;
    if (OwMineLog())
      printf("ow pound p%d lands at %d,%d\n", player, tx, ty), fflush(stdout);
    return;
  }
  if (!player_in_air_flag || player_swimming_flag || player_climbing_flag || player_cape_flying_phase ||
      player_riding_yoshi_flag || v->open || !OwWears(v, kOwItemHeavyBoots) || (v->pound && (int8)player_yspeed < 0)) {
    v->pound = 0;  // Also after a bounce off someone's head.
    return;
  }
  if ((io_controller_press1 & 4) && (g_ow.acts[player].aimed == kOwAimPointer || !OwItemIsBlock(OwInvSelectedItem(v)) || (int8)player_yspeed >= 0))
    v->pound = 1;
  if (v->pound)
    player_xspeed = 0, player_yspeed = 64;
}

static bool OpenAir(uint8_t tile) { return tile == kOwAir || OwHillBody(tile); }  // Hills stand behind the field.

// Use on the plant or its soil. A food that doubles as seed is eaten away from a plot.
static void FarmAction(int slot, int tx, int ty) {
  OwInv *v = &g_ow.inv[slot];
  int item = OwInvSelectedItem(v), x = g_ow.window_x0 + tx;
  if (item != 86 && item != 87 && item != 121 && !OwCropProduct(item) && !OwFoodHeal(item) && item != kOwItemLifeHeart && item) return;
  if (item == kOwItemLifeHeart) {  // Ticket 217: one heart more, for good.
    if (OwHpGrow(&g_ow.hp[slot])) {
      OwInvTakeSelected(v);
      io_sound_ch3 = 5;  // The 1-up.
      if (OwMineLog()) printf("ow heart p%d max %d\n", OwZonePlayer(slot), OwHpMax(&g_ow.hp[slot])), fflush(stdout);
    }
    return;
  }
  if ((!OwFoodHeal(item) || OwCropProduct(item)) && AimTile(tx, ty) >= 0) {
    if (OpenAir(OwTileAt(x, ty))) ty++;
    int y = g_ow.window_y0 + ty;
    if (item == 86 || OwPlotAt(&g_ow.farm, x, y)) {
      const OwPlot *plot = OwPlotAt(&g_ow.farm, x, y);
      bool ripe = plot && OwCropStage(plot, g_ow.clock) == 3;
      if (ty > 0 && AimTile(tx, ty) >= 0 && OpenAir(OwTileAt(x, ty - 1)) &&
          OwEditAllowed(slot, tx, ty) && !OwIsNoBuild(x, y) &&
          OwFarmUse(&g_ow.farm, v, g_ow.seed, x, y, OwTileAt(x, ty), g_ow.clock)) {
        if (ripe) io_sound_ch3 = 11;  // Put away, as into the item box.
        else io_sound_ch1 = 1;
        if (OwMineLog())
          printf("ow farm p%d at %d,%d item %d stage %d\n", slot, x, y, item,
                 OwCropStage(OwPlotAt(&g_ow.farm, x, y), g_ow.clock)), fflush(stdout);
      }
      return;
    }
  }
  if (OwEat(&g_ow.farm.meals[OwZonePlayer(slot)], v)) io_sound_ch1 = 6;  // Yoshi's gulp.
}

// The bounce cap (ticket 084d) goes on the ground under the tile aimed at, for 10 seconds; using it again moves it.
static void PlaceCap(int player, int tx, int ty) {
  int sx, sy, fall = 0;
  bool ground = tx >= 0 && AimTile(tx, ty) >= 0 && !AimSolid(AimTile(tx, ty));
  while (ground && fall < 4 && AimTile(tx, ty + 1) >= 0 && !AimSolid(AimTile(tx, ty + 1))) ty++, fall++;
  if (!ground || AimTile(tx, ty + 1) < 0 || !AimSolid(AimTile(tx, ty + 1)) || !OwWorldOn() ||
      OwFortAt(g_ow.seed, g_ow.window_x0 + tx, g_ow.window_y0 + ty, &sx, &sy)) {
    io_sound_ch3 = 42;
    return;
  }
  g_ow.caps[OwZonePlayer(player)] = (OwCap){g_ow.window_x0 + tx, g_ow.window_y0 + ty, g_ow.clock + kCapFrames};
  io_sound_ch3 = 8;
  if (getenv("SMW_OW_LOG"))
    printf("ow cap f%u p%d at %d,%d\n", g_ow.clock, player, g_ow.window_x0 + tx, g_ow.window_y0 + ty), fflush(stdout);
}

// The cloud jar (ticket 086d): a bridge from the tile aimed at, away from the player, up to the first thing in its way.
// Without a pointer it begins in front of the feet, level with the ground.
static void ThrowJar(int player, int tx, int ty) {
  OwJar *jar = &g_ow.jars[OwZonePlayer(player)];
  int sx, sy, n = 0, side = OwAimSide(player), dir = (side ? side == 2 : player_facing_direction & 1) ? 1 : -1;
  bool ready = OwWorldOn() && tx >= 0 && (!jar->n || g_ow.clock + kJarFrames >= jar->until + kJarWait) &&
               !OwFortAt(g_ow.seed, g_ow.window_x0 + ((player_xpos + 8) >> 4), g_ow.window_y0 + ((player_ypos + 24) >> 4), &sx, &sy);  // Nor out through its wall.
  if (!g_ow.acts[player].aimed) ty = ((int16)player_ypos + 32) >> 4;
  for (; ready && n < kJarTiles; n++) {
    int x = tx + dir * n;
    if (AimTile(x, ty) < 0 || !OpenAir(OwTileAt(g_ow.window_x0 + x, ty)) || OwFortAt(g_ow.seed, g_ow.window_x0 + x, g_ow.window_y0 + ty, &sx, &sy)) break;
  }
  if (getenv("SMW_OW_LOG"))
    printf("ow jar f%u p%d at %d,%d: %d tiles\n", g_ow.clock, player, g_ow.window_x0 + tx, g_ow.window_y0 + ty, n), fflush(stdout);
  if (!n) {
    io_sound_ch3 = 42;
    return;
  }
  *jar = (OwJar){g_ow.window_x0 + (dir > 0 ? tx : tx - n + 1), g_ow.window_y0 + ty, n, g_ow.clock + kJarFrames};
  io_sound_ch3 = 8;
}

// Nobody stands on it: whoever falls on a cap, anyone's, is thrown up.
static void CapBounce(int player) {
  if (!OwWorldOn() || !player_in_air_flag || (int8)player_yspeed <= 0) return;
  for (int i = 0; i < kOwPlayers; i++) {
    const OwCap *cap = &g_ow.caps[i];
    int dx = (int16)player_xpos - (cap->x - g_ow.window_x0) * 16, dy = (int16)player_ypos + 32 - (cap->y - g_ow.window_y0) * 16;
    if (cap->until <= g_ow.clock || abs(dx) >= 20 || dy < 2 || dy >= 14) continue;
    OwCapLaunch();
    if (getenv("SMW_OW_LOG"))
      printf("ow cap f%u bounces p%d\n", g_ow.clock, player), fflush(stdout);
    return;
  }
}

static void DoorEnds(int tx, int ty, int *top, int *bottom) {
  *top = *bottom = ty;
  while (OwDoor(OwTileAt(g_ow.window_x0 + tx, *top - 1))) --*top;
  while (OwDoor(OwTileAt(g_ow.window_x0 + tx, *bottom + 1))) ++*bottom;
}

bool OwDoorToggle(int tx, int ty) {
  int tile = OwTileAt(g_ow.window_x0 + tx, ty), top, bottom;
  if (!OwDoor(tile)) return false;
  DoorEnds(tx, ty, &top, &bottom);
  if (tile == kMatDoor) player_xpos = StepClear((int16)player_xpos, tx);
  for (int y = top; y <= bottom && tile == kMatDoor; y++)
    if (BodyInTile(tx, y, -1)) return io_sound_ch3 = 42, true;
  for (int y = top; y <= bottom; y++) OwApplyTile(tx, y, OwTileToMap16(tile == kMatDoor ? kMatDoorShut : kMatDoor));
  for (int y = top; y <= bottom && tile == kMatDoorShut; y++)  // Water behind it comes through, either way.
    FlowOpen(g_ow.window_x0 + tx - 1, g_ow.window_y0 + y), FlowOpen(g_ow.window_x0 + tx + 1, g_ow.window_y0 + y);
  io_sound_ch3 = 15;
  if (OwMineLog()) printf("ow door f%u %s at %d,%d\n", g_ow.clock, tile == kMatDoor ? "shut" : "open", g_ow.window_x0 + tx, g_ow.window_y0 + bottom), fflush(stdout);
  return true;
}

void OwDoorBreak(int tx, int ty) {
  int top, bottom;
  DoorEnds(tx, ty, &top, &bottom);
  for (int y = top; y <= bottom; y++) OwSetTile(tx, y, kMap16Blank);
  io_sound_ch3 = 7;
  if (OwMineLog()) printf("ow door f%u broken at %d,%d\n", g_ow.clock, g_ow.window_x0 + tx, g_ow.window_y0 + bottom), fflush(stdout);
}

bool OwDoorUse(int player) {
  int tx, ty, right = player_facing_direction & 1;
  if (g_ow.acts[player].aimed == kOwAimStepped && OwPlayerTarget(player, &tx, &ty) && OwDoorToggle(tx, ty)) return true;
  static const int8_t ahead[] = {1, 0, -1};
  for (int i = 0; i < 3; i++) {
    OwAimStepped((int16)player_xpos, (int16)player_ypos, right, ahead[i], 0, &tx, &ty);
    if (OwDoorToggle(tx, ty)) return true;
  }
  return false;
}

void OwPlayerEdit(int player) {
  OwBossPlayer(player);
  StepThrows(player);
  OwSwing *swing = &g_ow.swing[player];
  if (swing->left && !--swing->left)
    *swing = (OwSwing){0};
  if (g_ow.dig_cooldown[player])
    g_ow.dig_cooldown[player]--;
  if (player_current_state) {  // Hurt or dying: the mine is cancelled (the hurt path also clears it).
    OwMineCancel(player);
    return;
  }
  if (!g_ow.inv[player].open) OwFortPush(player), OwFortBounce(player);
  OwFortHaunt(player);
  OwFortCrush(player);
  OwFortBurn(player);
  CapBounce(player);
  Pound(player);
  if (player_current_power_up == 2 && timer_active_cape_spin) {
    CutFoliage(player, (OwToolRect){player_xpos - 16, player_ypos + 8, 48, 24});
    OwBossToolHit(player, kOwItemCape, player_xpos - 16, player_ypos + 8, 48, 24);
  }
  int tx, ty;
  if (!OwPlayerTarget(player, &tx, &ty))
    tx = ty = -1;  // Not a tile: nothing below acts on it, and a running mine stops.
  OwInv *inv = &g_ow.inv[player];
  int hand = inv->hand;
  if (g_ow.bombs[player].pending)
    PlaceBomb(player, tx, ty);
  if (OwItem(swing->item)->tool.kind == kToolMelee) {
    if (!swing->left)
      swing->left = OwItem(swing->item)->tool.swing_frames;
    OwToolRect box = OwToolHitBox(player);
    if (!OwToolAttack(player, swing->item, &swing->hits, box) && (swing->villager || !swing->hits))  // A blow at an enemy spares whoever is beside it.
      OwFolkAttack(player, OwItem(swing->item)->tool.damage, &swing->hits, box, swing->villager);
    CutFoliage(player, box);
    return;
  }
  const OwActs *a = &g_ow.acts[player];
  bool press = a->press & kOwActBreak;
  if (press && OwItem(OwInvSelectedItem(&g_ow.inv[player]))->tool.kind == kToolDig)
    *swing = (OwSwing){ .item = OwInvSelectedItem(&g_ow.inv[player]),
                        .left = OwItem(OwInvSelectedItem(&g_ow.inv[player]))->tool.swing_frames, .side = OwAimSide(player) };
  if (OwItem(swing->item)->tool.kind == kToolDig && swing->left) {  // Ticket 210: the swing also hits enemies, every frame; the digging goes on. No OwFolkAttack: a tool does not hurt villagers.
    OwToolRect box = OwToolHitBox(player);
    OwToolAttack(player, swing->item, &swing->hits, box);
  }
  if (g_ow.mine_left[player])
    OwMineContinue(player, tx, ty);
  else if ((press || ((a->held & kOwActBreak) && !g_ow.dig_cooldown[player])) && !TakeWall(player, tx, ty))  // Held: on to the next block, after a gap.
    OwMineStart(player, tx, ty);
  int site = OwSitePick(player, tx, ty);
  if ((a->press & kOwActPlace) && !inv->open && site < 0 && hand == inv->hand)
    FarmAction(player, tx, ty);
  if (hand != inv->hand) {  // The last food or bomb already took this press.
    g_ow.acts[player].used |= kOwActPlace;
    return;
  }
  if (site >= 0 && (a->held & kOwActPlace) && !inv->open) {
    int belt = inv->selected;
    OwInvSelect(inv, site);
    OwPlace(player, tx, ty);
    inv->selected = belt;
    inv->hand = hand && inv->count[hand] ? hand : 0;
  } else if ((a->press & kOwActPlace) && OwInvSelectedItem(&g_ow.inv[player]) == kOwItemBounceCap)
    PlaceCap(player, tx, ty);
  else if ((a->press & kOwActPlace) && OwInvSelectedItem(&g_ow.inv[player]) == kOwItemCloudJar)
    ThrowJar(player, tx, ty);
  else if ((a->held & kOwActPlace) && OwPlaceTarget(player, &tx, &ty)) {
    int cx, cy, row = Trowel(player) ? 3 : 1;  // Away from the player.
    OwAimAnchor(player_xpos, player_ypos, &cx, &cy);
    bool flat = abs(tx - cx) >= abs(ty - cy);
    int dx = flat ? tx < cx ? -1 : 1 : 0, dy = flat ? 0 : ty < cy ? -1 : 1;
    for (int i = 0; i < row; i++) {
      if (row > 1) g_ow.dig_cooldown[player] = 0;
      OwPlace(player, tx + i * dx, ty + i * dy);
      if (hand != inv->hand) break;
    }
  }
  // Holding the trigger past the last bag item must not spend the belt stack.
  if (hand && !inv->hand) g_ow.acts[player].used |= kOwActPlace;
}

// Ticket 037: a hit cancels the mining of the hit player (loaded context, as in OwPlayerHurt).
void OwMineCancel(int player) {
  g_ow.swing[player] = (OwSwing){0};
  g_ow.mine_left[player] = 0;
}