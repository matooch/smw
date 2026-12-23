// Open-world enemy spawning (ticket 050): enemies appear in the world, decided by OwSpawnPick
// (ticket 040) inside the simulated frame, so every machine spawns the same enemies at the same
// frames. Called from OwBootStep (src/ow_mode.c) while in-level, after the window rebase; the
// step itself runs once every 8 simulated frames.
//
// Deterministic (WORKFLOW rule 7): the candidate column comes from the frame number and OwHash3 -
// no libc random, no floats, no clock reads. Everything the decision reads (the frame counter,
// the camera, the sprite slots, g_ow.clock) is in the rollback snapshot or identical on every
// machine, and g_ow.spawns counts the spawns in the snapshot and the gameplay hash.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_mode.h"
#include "ow_folk_game.h"
#include "ow_zones.h"
#include "common_cpu_infra.h"
#include "ow_spawn.h"
#include "ow_clock.h"
#include "ow_rng.h"
#include "ow_level.h"
#include "ow_edit.h"
#include "ow_fort.h"
#include "ow_world.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "snes/snes.h"

// SMW_OW_SPAWN=0 turns spawning off; it is on by default in open-world mode.
static int SpawnEnabled(void) {
  static int enabled = -1;
  if (enabled < 0) {
    const char *s = getenv("SMW_OW_SPAWN");
    enabled = s ? atoi(s) : 1;
  }
  return enabled;
}

// SMW_OW_LOG=1: log every spawn (the same switch as the open-world hurt and respawn logs).
static int SpawnLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// The 12 normal sprite slots, the range ProcessNormalSprites walks (ow_shift.c shifts the same 12).
enum { kNormalSlots = 12 };

// The open-world enemies alive now: normal slots with a status whose sprite id is in
// OwEnemyBySprite (ticket 050). Items, smoke and the other non-enemy sprites do not count.
static int OwAliveEnemies(void) {
  int n = 0;
  for (int k = 0; k < kNormalSlots; k++)
    if (spr_current_status[k] && OwEnemyBySprite(spr_spriteid[k]))
      n++;
  return n;
}

// Read the live zone's edited tiles. Keep protected air distinct from a
// solid so it cannot become a floor or ceiling during the search.
static int SpawnRow(int wx, int playerRow, bool cave, bool ceiling, bool water) {
  uint8_t column[kOwWindowH];
  OwVillage outpost = {0};
  if (g_ow.window_y0 + kOwWindowH > 200)
    outpost = OwOutpostAt(g_ow.seed, wx);
  for (int y = 0; y < kOwWindowH; y++) {
    int wy = g_ow.window_y0 + y;
    int tile = OwTileAt(wx, y);
    bool protected = tile == kMatCastleStone || OwIsNoBuild(wx, wy) ||
        (outpost.count && wy >= outpost.floor - 7 && wy <= outpost.floor + 2);
    if (water) {
      column[y] = tile == kMatWater && !protected ? kSpawnFree : kSpawnBlocked;
      continue;
    }
    column[y] = protected || OwLiquid(tile) ? kSpawnBlocked : OwPassable(tile) && !OwOneWay(tile) ? kSpawnFree : kSpawnSolid;
    int sx, sy;  // Under the cloud tower lies open ground.
    if (!cave && protected && OwFortAt(g_ow.seed, wx, wy, &sx, &sy)) continue;
    // Outside, half the columns put an enemy on the hill and half on the ground in front of it.
    if (!cave && (!OwPassable(tile) || (OwOneWay(tile) && OwHash3(g_ow.seed + 164, wx, 0) & 1)))
      return y && column[y] == kSpawnSolid && column[y - 1] == kSpawnFree ? y - 1 : -1;
  }
  if (water) {
    for (int i = 0; i <= 20; i++) {
      int row = playerRow + (i % 2 ? -(i + 1) / 2 : i / 2);
      if ((unsigned)row < kOwWindowH && column[row] == kSpawnFree) return row;
    }
    return -1;
  }
  return cave ? OwCaveSpawnRow(column, kOwWindowH, playerRow, ceiling) : -1;
}

static void SpawnInSlot(int k, uint8 id, int x, int y, uint32_t frame) {
  SetSprXYPos(k, (uint16_t)x, (uint16_t)y);
  spr_current_status[k] = 1;
  spr_spriteid[k] = id;
  InitializeNormalSpriteRAMTables(k);
  spr_load_status_table_index[k] = 0xff;  // Not loaded from a level's sprite list.
  g_ow.spawns++;
  if (SpawnLog())
    printf("ow spawn f%u id %02x x %d y %d\n", (unsigned)frame, (unsigned)id, x, y), fflush(stdout);
}

bool OwSpawnEnemy(uint8_t id, int x, int y) {
  uint8_t k = FindFreeNormalSpriteSlot_LowPriority();
  if (k == 0xff)
    return false;
  SpawnInSlot(k, id, x, y, g_ow.clock);
  return true;
}

// Spike 079: SMW_OW_SPAWN=id,x,y replaces random spawns with one encounter.
// Window pixels after rebase, decimal or 0x-prefixed. Use identical settings
// on both peers. Frame 312 falls inside the first self-check replay.
static bool DebugSpawn(uint32_t frame) {
  const char *spec = getenv("SMW_OW_SPAWN");
  if (!spec || !strchr(spec, ','))
    return false;
  int id, x, y;
  char extra;
  if (sscanf(spec, "%6i,%6i,%6i%c", &id, &x, &y, &extra) != 3 ||
      (unsigned)id > 0xc8 || (unsigned)x >= kOwWindowW * 16 ||
      (unsigned)y >= kOwWindowH * 16 || (id == 0x29 && (y & 255) >= 0x70))
    return true;  // Sprite 29 indexes a seven-entry table with bits 4..7 of Y.
  if (frame == 312) {
    int first = id == 0xa9 ? 4 : FindFreeNormalSpriteSlot_LowPriority();
    int last = id == 0xa9 ? 7 : first;  // Reznor's controller is slot 7, checking slots 4..7.
    if (first < 0 || last >= kNormalSlots)
      return true;
    for (int k = first; k <= last; k++)
      if (spr_current_status[k])
        return true;
    for (int k = first; k <= last; k++)
      SpawnInSlot(k, id, x, y, frame);
  }
  if (SpawnLog() && frame >= 312 && frame % 32 == 0) {
    for (int k = 0; k < kNormalSlots; k++)
      if (spr_current_status[k] && spr_spriteid[k] == id)
        printf("ow probe f%u slot %d status %d state %d xy %d,%d mode %d nmi %02x end %d\n",
               (unsigned)frame, k, spr_current_status[k], spr_table00c2[k], GetSprXPos(k),
               GetSprYPos(k), misc_level_mode_setting, misc_nmito_use_flag, timer_end_level);
    fflush(stdout);
  }
  return true;
}

static bool NearVillage(int wx) {
  int left;
  for (int dx = -60; dx <= 60; dx++)
    if (OwVillageSite(g_ow.seed, wx + dx, &left)) return true;
  return false;
}

// These sprites can follow the player across habitat boundaries. Retire
// them without a kill when they leave, including after a window shift.
static void CheckHabitat(void) {
  for (int k = 0; k < kNormalSlots; k++) {
    if (spr_current_status[k] != 8) continue;
    uint8_t id = spr_spriteid[k];
    bool fish = id == 0x15 || id == 0xc2 || id == 0xc3;
    if (!fish && !OwGhost(id) && id != kOwSprLakitu) continue;
    int wx = g_ow.window_x0 + (((int16)GetSprXPos(k) + 8) >> 4);
    int row = ((int16)GetSprYPos(k) + 8) >> 4;
    if (id == kOwSprLakitu) {
      if (!NearVillage(wx)) continue;
      int cloud = sprites_lakitu_cloud_slot_index;
      if (cloud < kNormalSlots && spr_spriteid[cloud] == 0x87) spr_current_status[cloud] = 0;
    } else {
      int depth;
      int biome = OwDeepBiomeAt(g_ow.seed, wx, g_ow.window_y0 + row, &depth);
      if (fish ? biome == kBiomeIdFloodedMaze && (unsigned)row < kOwWindowH && OwTileAt(wx, row) == kMatWater
               : biome == kBiomeIdGhostCellar) {
        // Ghosts go through walls, but the rooms of a stronghold have only their own.
        int sx, sy, f = fish ? 0 : OwFortAt(g_ow.seed, wx, g_ow.window_y0 + row, &sx, &sy), room = f ? OwFortRoomAt(f - 1, sx, sy) : 0;
        if (!room || OwFortHaunted(f - 1, room)) continue;
      }
    }
    spr_current_status[k] = 0;
  }
}

// One spawn decision per 8 simulated frames (ticket 050). Called from OwBootStep while
// misc_game_mode == 20, after the window rebase. The frame counter is in the rollback snapshot
// and advances the same on every machine, so the same frames decide the same spawns everywhere.
void OwSpawnGameStep(void) {
  uint32_t frame = g_ow.clock;  // Review 050: in the snapshot; snes_frame_counter is native and not rolled back.
  CheckHabitat();
  if (frame % 8 || DebugSpawn(frame) || !SpawnEnabled() || OwBossQuiet())
    return;
  // Scripts 22 and 20 use the normal spawn path with one fixed sparring partner.
  int script = getenv("SMW_OW_SCRIPT") ? atoi(getenv("SMW_OW_SCRIPT")) : 0;
  bool sparring = script == 22 || script == 20;
  if (script == 20 && frame == 400) {
    // Cover the target so autotiling keeps it dirt instead of grass.
    int tx = (player_xpos >> 4) + 3, ty = (player_ypos >> 4) - 2;
    OwSetTile(tx, ty - 1, OwTileToMap16(kOwGrass));
    OwSetTile(tx, ty, OwTileToMap16(kOwDirt));
  }
  if (sparring && frame != 288)
    return;
  // The candidate column: 6 to 8 tiles past the left or right edge of the camera, alternating
  // sides by frame; the distance comes from the frame number and OwHash3, no libc random.
  int side = (int)((frame >> 3) & 1);  // 0: past the left edge, 1: past the right edge.
  uint32_t h = OwHash3(g_ow.seed, (int32_t)frame, (int32_t)side);
  int dist = 6 + (int)(h % 3);  // Review 050: past the widescreen margin (about 4.5 columns each side).
  int camcol = mirror_current_layer1_xpos >> 4;  // The camera's left edge, in level columns.
  int wx = g_ow.window_x0 + camcol + (side ? 16 + dist : -dist);
  if (sparring) wx = g_ow.window_x0 + (player_xpos >> 4) + (script == 20 ? 5 : 4);
  if (wx < g_ow.window_x0 || wx >= g_ow.window_x0 + kOwWindowW)
    return;  // Outside the window: no spawn this step.
  // The last occupied tile at the player's feet, in this zone's window.
  int px = g_ow.window_x0 + (((int16)player_xpos + 8) >> 4);
  int playerRow = ((int16)player_ypos + 31) >> 4;
  bool cave = !sparring && OwUndergroundTable(OwSpawnBiome(g_ow.seed, px, g_ow.window_y0 + playerRow));
  int sx, sy;
  if (!cave && OwFortAt(g_ow.seed, px, g_ow.window_y0 + playerRow, &sx, &sy)) return;  // Up in the tower.
  // Underground, roll at player depth first so the sprite determines
  // which attachment to search for. Both candidate columns are offscreen.
  int airrow = cave ? playerRow : SpawnRow(wx, playerRow, false, false, false);
  if (!cave && airrow < 0) return;
  int biome = OwSpawnBiome(g_ow.seed, wx, g_ow.window_y0 + airrow);
  if (cave != OwUndergroundTable(biome)) return;
  uint8_t id = sparring ? kOwSprKoopaGreen :
      OwSpawnPick(g_ow.seed, frame, wx, g_ow.window_y0 + airrow, biome,
                  OwAliveEnemies(), OwIsNight(g_ow.clock));
  if (!id) return;
  if (id == kOwSprLakitu || id == kOwSprBigBoo) {
    for (int k = 0; k < kNormalSlots; k++)
      if (spr_current_status[k] && spr_spriteid[k] == id) return;
    if (id == kOwSprLakitu && NearVillage(wx)) return;
  }
  if (cave) {
    airrow = SpawnRow(wx, playerRow, true, id == kOwSprSwooper || id == kOwSprSpikeTop, biome == kBiomeIdFloodedMaze);
    if (airrow < 0 || OwSpawnBiome(g_ow.seed, wx, g_ow.window_y0 + airrow) != biome)
      return;
  }
  if (OwSpawnNearTorch(wx, airrow, OwTorchAt)) return;
  // Sprite coordinates are the top left. Align with the checked column.
  int offset = sparring ? 8 : 0;  // Preserve the scripted encounter coordinates.
  int x = (wx - g_ow.window_x0) * 16 + offset;
  int y = airrow * 16 + offset;
  // The stock spawn pattern (SpawnSprite in ow_shift.c, LoadOneSprite in smw_02.c): a free slot,
  // the position, status 1 (init), the id, then the RAM tables. Status 1 runs SprStatus01_Init
  // next frame, which sets status 8 and calls the sprite's init.
  uint8_t k = FindFreeNormalSpriteSlot_LowPriority();
  if (k == 0xff)
    return;  // No free slot.
  SpawnInSlot(k, id, x, y, frame);
  if (SpawnLog())
    printf("ow spawn table %d world %d,%d\n", biome, wx, g_ow.window_y0 + airrow), fflush(stdout);
}

static unsigned PlayersInVillage(OwVillage v) {
  unsigned mask = 0;
  for (int p = 0; p < (g_simultaneous_coop ? OwZoneSlots() : 1); p++) {
    if (!SmwCoopPlayerAlive(p) || *SmwPlayerCtxByte(p, &player_current_state) == 9) continue;
    int x = g_ow.window_x0 + ((*(int16 *)SmwPlayerCtxByte(p, &player_xpos) + 8) >> 4);
    int y = g_ow.window_y0 + ((*(int16 *)SmwPlayerCtxByte(p, &player_ypos) + 32) >> 4);
    if (x >= v.left && x <= v.right && abs(y - v.floor) <= 8) mask |= 1u << p;
  }
  return mask;
}

static void RaidDamage(int k, OwRaider *a, const OwVillage *v) {
  int x = ((int16)GetSprXPos(k) + 8) >> 4;
  int y = ((int16)GetSprYPos(k) + 8) >> 4;
  static const int dx[] = {-1, 1, 0, 0}, dy[] = {0, 0, -1, 1};
  for (int i = 0; i < 4; i++) {
    int col = x + dx[i], row = y + dy[i];
    if ((unsigned)col >= kOwWindowW || (unsigned)row >= kOwWindowH) continue;
    int wx = g_ow.window_x0 + col, wy = g_ow.window_y0 + row;
    uint8_t tile = OwTileAt(wx, row);
    OwPlot *plot = OwPlotAt(&g_ow.farm, wx, wy);
    if (plot && plot->seed) OwUproot(&g_ow.farm, wx, wy);
    // Zones journal placements immediately. Without zones the live
    // window itself holds pending edits until the next flush.
    uint8_t edit;
    if (g_ow_zones && !OwStoreFind(&g_ow.edits, wx, wy, &edit)) continue;
    if (!OwRaidTarget(v, wx, wy, tile, OwGenTile(g_ow.seed, wx, wy))) continue;
    if (a->x != wx || a->y != wy || a->tile != tile) {
      a->x = wx;
      a->y = wy;
      a->tile = tile;
      a->ticks = 0;
    }
    if (++a->ticks == 45) {
      OwSetTile(col, row, kMap16Blank);
      a->ticks = 0;
    }
    return;
  }
  a->ticks = 0;
}

// Keep the green Koopa leader and the two Kingdom walkers.
static void SendRaiders(OwRaid *r, OwVillage v, unsigned missing) {
  int count;
  const OwSpawnEntry *defs = OwEnemyTable(kBiomeIdKingdom, &count);
  for (int i = 0; i < 9; i++) {
    if (!(missing & (1u << i))) continue;
    int k = 11;
    while (k >= 0 && spr_current_status[k]) k--;
    if (k < 0) return;  // Retry outstanding arrivals when a slot opens.
    int wx = (i & 1) ? v.right - i / 2 : v.left + i / 2;
    int col = wx - g_ow.window_x0, row = v.floor - 1 - g_ow.window_y0;
    if ((unsigned)col >= kOwWindowW || (unsigned)row >= kOwWindowH) continue;
    while (row >= 0 && !OwPassable(OwTileAt(wx, row))) row--;
    if (row < 0 || OwSpawnNearTorch(wx, row, OwTorchAt)) continue;
    const OwEnemyDef *def = OwEnemyBySprite(defs[i ? OwHash3(g_ow.seed + i, v.left, r->night) % count : 1].sprite);
    SetSprXYPos(k, col * 16, row * 16);
    spr_current_status[k] = 1;
    spr_spriteid[k] = def->sprite;
    InitializeNormalSpriteRAMTables(k);
    spr_load_status_table_index[k] = 0xff;
    spr_property_bits167a[k] |= 4;  // Keep the far edge alive outside the camera.
    g_ow.spr_hp[k] = i ? 0 : def->hp + 3;
    g_ow.raider[k] = (OwRaider){.member = i + 1, .sprite = def->sprite};
    g_ow.spawns++;
    if (SpawnLog())
      printf("ow raid f%u member %d slot %d x %d hp %d\n", g_ow.clock, i, k, wx, i ? def->hp : g_ow.spr_hp[k]), fflush(stdout);
  }
}

void OwRaidStep(void) {
  uint32_t phase = g_ow.clock % kOwDayFrames;
  if (phase && phase < kRaidDusk) return;
  uint32_t day = g_ow.clock / kOwDayFrames, night = day + (phase != 0);
  OwRaid *local = OwRaidFind(&g_ow.raids, g_ow.raid_left, night);
  unsigned present = 0;
  for (int k = 0; k < kNormalSlots; k++) {
    OwRaider *a = &g_ow.raider[k];
    if (!a->member) continue;
    unsigned bit = 1u << (a->member - 1);
    int status = spr_current_status[k];
    if (!local || !(local->survivors & bit) || spr_spriteid[k] != a->sprite || (status != 1 && status != 8)) {
      // A room reload can clear the entire slot table. Only a defeat
      // (death animation, shell or conversion) removes a member.
      if (local && status && status != 1) local->survivors &= ~bit;
      *a = (OwRaider){0};
    } else if (!phase || !g_ow.town.count || g_ow.town.left != local->left) {
      // Unloading the village is not a kill. Recreate survivors on return.
      spr_current_status[k] = g_ow.spr_hp[k] = 0;
      *a = (OwRaider){0};
    } else {
      present |= bit;
    }
  }
  if (!g_ow.town.count || g_ow.town.floor > 200) return;
  int left = g_ow.town.left;
  OwRaid *r = OwRaidFind(&g_ow.raids, left, night);
  if (!r && phase != kRaidDusk) return;
  OwVillage v = OwVillageAt(g_ow.seed, left);
  unsigned players = PlayersInVillage(v);
  if (!phase) {
    if (SpawnLog())
      printf("ow raid dawn village %d survivors %u players %u\n", left, r->survivors, players), fflush(stdout);
    if (!r->survivors) {
      int reward = 20;
      for (int p = 0; p < 4; p++)
        if (OwIsResident(p, left)) reward += 10;
      for (int p = 0; p < 4; p++)
        if (players & (1u << p)) g_ow.coins[p] += reward, OwFolkRaidWon(p);
    }
    return;
  }
  if (!r && players) {
    const char *force = getenv("SMW_OW_RAID");
    if (force && atoi(force) && !g_ow.raids.forced)
      g_ow.raids.forced = 1;
    else if (!OwRaidDue(g_ow.seed, left, day))
      return;
    for (int i = 0; i < kRaidSites; i++) {
      if (g_ow.raids.sites[i].night == night) continue;
      r = &g_ow.raids.sites[i];
      int total = 5 + OwHash3(g_ow.seed + 115, left, day) % 5;
      *r = (OwRaid){left, night, (1u << total) - 1};
      break;
    }
  }
  if (!r || !r->survivors) return;
  if (players) {
    g_ow.raid_left = left;
    SendRaiders(r, v, r->survivors & ~present);
  }
  for (int k = 0; k < kNormalSlots; k++)
    if (g_ow.raider[k].member && spr_current_status[k] == 8)
      RaidDamage(k, &g_ow.raider[k], &v);
}
