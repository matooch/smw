// Open-world mode (ticket 004): --open-world SEED boots straight into one level.
//
// The stock boot goes title -> file select -> player select -> overworld map, then
// game mode 11 loads a level (GameMode11_LoadSublevel_0096D5 -> LoadLevel ->
// GameMode12_PrepareLevel -> fade -> mode 20 GameMode14_InLevel). Here we keep that
// level-load path but enter it directly: no title, file select, player select or
// overworld map ever runs. The seed is stored for later tickets; the level is fixed.
//
// One game file is edited (src/smw_00.c): InitAndMainLoop_ProcessGameMode checks
// g_ow.active and runs the boot sequence once before the mode dispatch. Everything
// else lives in this file.
#include <stdio.h>
#include <stdlib.h>
#include "ow_mode.h"
#include "ow_emote.h"
#include "ow_look.h"
#include "ow_landmark.h"
#include "ow_chasm.h"
#include "ow_use.h"
#include "ow_haunt_game.h"
#include "ow_hud.h"
#include "ow_craft.h"
#include "ow_egg.h"
#include "ow_music.h"
#include "ow_trade.h"
#include "ow_cam.h"
#include "ow_aim.h"
#include "ow_arena.h"
#include "ow_edit.h"
#include "ow_items.h"
#include "ow_gen2.h"
#include "ow_village.h"
#include "ow_clock.h"
#include "ow_console.h"
#include "ow_level.h"
#include "ow_craft.h"
#include "ow_world.h"
#include "ow_rebase.h"
#include "ow_saveio.h"
#include "ow_zones.h"
#include "ow_pvp.h"
#include "ow_enemy.h"
#include "ow_spawn.h"
#include "ow_folk_game.h"
#include "ow_fort_game.h"
#include "ow_jobs_game.h"
#include "ow_lesson.h"
#include "ow_plan_game.h"
#include "ow_yoshi_game.h"
#include "coop.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "assets/smw_assets.h"
#include "snes/saveload.h"
#include "util.h"

OwState g_ow;
bool g_ow_zones, g_ow_zone_blob;

bool OwIsResident(int player, int32_t village) {
  return g_ow.claims.house[player] && g_ow.claims.left[player] == village;
}

void OwSaveLoad(SaveLoadInfo *sli) {
  // Field by field: no struct padding in the bytes, so snapshots and hashes are stable.
#define X(v) sli->func(sli, &g_ow.v, sizeof(g_ow.v))
  X(seed); X(active); X(booted); X(inv); X(hp); X(coins); X(dig_cooldown); X(acts); X(mine_x); X(mine_y); X(mine_left); X(mine_total); X(swing); X(throws); X(bombs); X(window_x0); X(window_y0); X(respawn_who); X(respawn_y0); X(respawn_ypos); X(spawn_x); X(town); X(spawns); X(spr_hp); X(frozen); X(spr_paid); X(spr_wild); X(ghost); X(raider); X(raid_left); X(arena); X(arena_floor); X(arena_x); X(arena_px); X(arena_py); X(tilt);
  if (g_ow_zone_blob) return;
  X(clock); X(refill); X(dialogue); X(claims); X(chests); X(sleeping); X(beds); X(story); X(bosses); X(caps); X(jars); X(no_build); X(forts); X(raids); X(folks); X(yoshis); X(farm); X(satchels); X(wells); X(towns); X(jobs); X(plans); X(flow); X(well_menu); X(map); X(rules); X(rules2); X(pvp); X(look); X(emote); X(quests); X(lesson); X(settle);
  OwWorldSetRules(g_ow.rules);
  // Ticket 107: the edit store is not copied. A snapshot holds the journal position; after a load the store seeks to it
  // by undoing (or redoing) journal entries, so a snapshot costs the same however many edits the world has.
  g_ow.snap_head = OwStoreHead(&g_ow.edits);  // On a save this is what is written; on a load the snapshot's value replaces it.
  X(snap_head);
  if (g_ow.snap_head != OwStoreHead(&g_ow.edits) && !OwStoreSeek(&g_ow.edits, g_ow.snap_head)) {
    fprintf(stderr, "Open world: rollback is older than the edit journal keeps (head %u -> %u)\n", (unsigned)OwStoreHead(&g_ow.edits), (unsigned)g_ow.snap_head);
    exit(1);
  }
#undef X
}

static uint32_t HashField(uint32_t h, const void *data, size_t size) {
  for (size_t i = 0; i < size; i++)
    h = (h ^ ((const uint8_t *)data)[i]) * 16777619u;
  return h;
}

uint32_t OwHash(uint32_t h) {
#define X(v) h = HashField(h, &g_ow.v, sizeof(g_ow.v))
  X(seed); X(active); X(booted); X(inv); X(hp); X(coins); X(dig_cooldown); X(acts); X(mine_x); X(mine_y); X(mine_left); X(mine_total); X(swing); X(throws); X(bombs); X(window_x0); X(window_y0); X(respawn_who); X(respawn_y0); X(respawn_ypos); X(spawn_x); X(town); X(spawns); X(spr_hp); X(frozen); X(spr_paid); X(spr_wild); X(ghost); X(raider); X(raid_left); X(arena); X(arena_floor); X(arena_x); X(arena_px); X(arena_py); X(tilt);
  if (g_ow_zone_blob) return h;
  X(clock); X(refill); X(dialogue); X(claims); X(chests); X(sleeping); X(beds); X(story); X(bosses); X(caps); X(jars); X(no_build); X(forts); X(raids); X(folks); X(yoshis); X(farm); X(satchels); X(wells); X(towns); X(jobs); X(plans); X(flow); X(well_menu); X(map); X(rules); X(rules2); X(pvp); X(look); X(emote); X(quests); X(lesson); X(settle);
  uint64_t store = OwStoreHash(&g_ow.edits);  // The running hash: O(1), whatever the number of edits.
  h = HashField(h, &store, sizeof(store));
#undef X
  return h;
}

// SMW_OW_SELFCHECK=1 (replaces ticket 006's one-shot snapshot test): every 300 frames save a rollback state,
// let the game run 60 frames while recording the inputs it was fed, load the state, run the same 60 frames again
// with those inputs the way a simultaneous-play rollback does (no sound), and compare the gameplay hashes.
#define kSelfCheckPeriod 300
#define kSelfCheckFrames 60
typedef struct SelfCheckFrame { uint32_t controllers; uint16 extra[kOwPlayers - 2]; uint8_t apu_port2; OwPad ow[kOwPlayers]; } SelfCheckFrame;

void OwSelfCheckFrame(uint32_t inputs) {
  if (g_ow_zones) {  // Zones: the state is every zone and the shared world (src/ow_zones.c).
    OwZonesSelfCheck(inputs);
    return;
  }
  OwShiftTestAfterFrame(inputs);
  static int enabled = -1;  // Read the environment once; later frames cost one compare.
  if (enabled < 0)
    enabled = getenv("SMW_OW_SELFCHECK") != NULL && g_ow.active;
  if (!enabled || !g_ow.booted)
    return;
  static ByteArray state;
  static SelfCheckFrame rec[kSelfCheckFrames];
  static int tick, recorded;
  static bool saved;
  if (!saved) {
    if (++tick < kSelfCheckPeriod)
      return;
    tick = recorded = 0;
    RtlSaveRollbackState(&state);
    saved = true;
    return;
  }
  rec[recorded++] = (SelfCheckFrame){ .controllers = inputs, .apu_port2 = g_ram[kSmwRam_APUI02] };
  for (int p = 2; p < kOwPlayers; p++) rec[recorded - 1].extra[p - 2] = RtlLocalPlayerInput(p);
  memcpy(rec[recorded - 1].ow, RtlOwPad(0), sizeof(rec[0].ow));
  if (recorded < kSelfCheckFrames)
    return;
  uint32_t live = CoopGameplayHash(), counter = snes_frame_counter;
  RtlLoadRollbackState(&state);
  for (int i = 0; i < kSelfCheckFrames; i++) {
    RtlCoopInput in = { .controllers = rec[i].controllers, .apu_port2 = rec[i].apu_port2, .rollback = true };
    memcpy(in.extra, rec[i].extra, sizeof(in.extra));
    memcpy(in.ow, rec[i].ow, sizeof(in.ow));
    RtlRunCoopFrame(&in, true);
    g_rtl_game_info->draw_ppu_frame();
  }
  uint32_t again = CoopGameplayHash();
  saved = false;
  if (live != again) {
    printf("ow selfcheck: MISMATCH frame %u (live %08x, replay %08x)\n", (unsigned)counter, live, again);
    fflush(stdout);
    exit(1);
  }
  printf("ow selfcheck: frame %u ok (snapshot %u bytes, %llu stored edits, journal head %u)\n", (unsigned)counter, (unsigned)state.size, (unsigned long long)g_ow.edits.count, (unsigned)OwStoreHead(&g_ow.edits));
  fflush(stdout);
}

// Inclusive world coordinates. Stage the mask before writing any edits so
// a bad or oversized debug box cannot leave a partially protected arena.
static bool CastleBox(const char *spec) {
  int x0, y0, x1, y1;
  char extra;
  if (sscanf(spec, "%9d,%4d,%9d,%4d%c", &x0, &y0, &x1, &y1, &extra) != 4 ||
      x1 < x0 || y1 < y0 || y0 < 0 || y1 >= kOwWorldRows ||
      (int64_t)(x1 - x0 + 1) * (y1 - y0 + 1) > kOwJournalN) {
    fprintf(stderr, "Invalid SMW_OW_CASTLESTONE box\n");
    return false;
  }
  OwNoBuild mask = g_ow.no_build;
  for (int y = y0 + 1; y < y1; y++)
    for (int x = x0 + 1; x < x1; x++)
      if (!OwMaskSet(&mask, x, y, true)) {
        fprintf(stderr, "Castle box exceeds no-build capacity\n");
        return false;
      }
  g_ow.no_build = mask;
  for (int y = y0; y <= y1; y++)
    for (int x = x0; x <= x1; x++) {
      bool wall = x == x0 || x == x1 || y == y0 || y == y1;
      OwStoreSet(&g_ow.edits, x, y, wall ? kMatCastleStone : kMatAir);
    }
  printf("ow castle box %d,%d to %d,%d (window %d,%d)\n", x0, y0, x1, y1, g_ow.window_x0, g_ow.window_y0);
  return true;
}

static bool CanStand(int x, int y) {  // For SMW_OW_FINDBIOME.
  uint8_t t = OwGenTile(g_ow.seed, x, y), up = OwGenTile(g_ow.seed, x, y - 1);
  return (!OwPassable(t) || OwOneWay(t)) && OwPassable(up) && !OwOneWay(up) && up != kOwLava && up != kMatSpikes;
}

bool OwFindBiome(int biome, int from, int want, int *spawn_x, int *row) {
  int width = OwWorldWidth(g_ow.rules);
  if (width && !OwInWorld(from)) from = OwWorldLeft();
  if ((unsigned)biome < kBiomeIdLavaLayer || biome == kOwBiomeDesert || biome == kOwBiomeSnow) {
    for (int i = 0; i < (width ? width : 20000); i++) {
      int x = from + i;
      if (width && x > OwWorldRight()) x -= width;
      int y = biome == kBiomeIdUpperCaverns ? 210 : biome == kBiomeIdDeepCaverns ? 340 : OwSurface2(g_ow.seed, x);
      if (OwSpawnBiome(g_ow.seed, x, y - 1) != biome || !CanStand(x, y)) continue;
      *spawn_x = x, *row = y;
      return true;
    }
    return false;
  }
  for (int i = 0; (unsigned)biome < kBiomeIdCount && i < (width ? width / 8 : 20000); i++)
    for (int cy = 0; cy <= kOwWorldRows / kOwBiomePocketH; cy++) {
      int x = from + i * 8, y = cy * kOwBiomePocketH + 30, cx, k, depth;
      if (width && x > OwWorldRight()) x -= width;
      OwPocketCell(x, y, &cx, &k);
      x = cx * kOwBiomePocketW + kOwBiomePocketW / 2;
      if (biome == kBiomeIdLavaLayer) y = 480;
      if (!OwInWorld(x) || y >= kOwWorldRows || OwDeepBiomeAt(g_ow.seed, x, y, &depth) != biome) continue;
      *spawn_x = x, *row = y - 30 + want;
      for (int d = 0; d < 60; d++) {  // The nearest column with somewhere to stand.
        int c = x + (d & 1 ? -d / 2 - 1 : d / 2), r = y - 30 + want;
        while (r < y - 10 + want && r < 500 && !CanStand(c, r)) r++;
        if (CanStand(c, r)) { *spawn_x = c, *row = r; break; }
      }
      return true;
    }
  return false;
}

// SMW_OW_BOSS=1: a lantern room and Bramblebrow's den at the start. Up at the gate starts the fight, as often as you like.
static void BossRoom(void) {
  int x = g_ow.spawn_x, y = OwStartY0(g_ow.seed, x) + 16;
  char spec[80];
  snprintf(spec, sizeof(spec), "%d,%d,%d,%d", x - 4, y - 9, x + 38, y);
  if (!CastleBox(spec)) return;
  for (int i = 3; i <= 8; i++)
    OwStoreSet(&g_ow.edits, x + 9, y - i, kMatCastleStone);
  OwBossTestRoom(kOwBossBramblebrow, &(OwArena){x + 10, x + 37, x + 9, x + 38, x - 3, x + 9, x, y, 8});
}

// SMW_OW_ARENA=lemmy, iggy, morton, ludwig, roy, wendy, larry or bowser (debug, tickets 084b and 084d to 084i): a lantern room and a gate to that boss's room at the start, open to the world on the left.
static void ArenaRoom(int kind) {
  int x = g_ow.spawn_x, y = OwStartY0(g_ow.seed, x) + 16;
  char spec[80];
  snprintf(spec, sizeof(spec), "%d,%d,%d,%d", x - 4, y - 9, x + 11, y);
  if (!CastleBox(spec)) return;
  for (int i = 1; i <= 8; i++) {
    if (i > 2) OwStoreSet(&g_ow.edits, x + 9, y - i, kMatCastleStone);
    if (i > 2) OwStoreSet(&g_ow.edits, x + 10, y - i, kMatCastleStone);
    else OwStoreSet(&g_ow.edits, x - 4, y - i, kMatAir);
  }
  OwBossTestRoom(kind, &(OwArena){x + 10, x + 10, x + 9, x + 9, x - 3, x + 9, x, y, 8});
}

void OwBoot(void) {
  if (g_ow.booted)
    return;
  OwCamInit();  // SMW_OW_CAMY / SMW_OW_CAMTUNE (debug camera tuning).
  g_ow.booted = true;
  g_ow.rules2 = OwSaveRules2();
  g_ow.rules = (uint8_t)OwSaveRules();  // Before anything is generated.
  OwWorldSetRules(g_ow.rules);
  // SMW_OW_X0=n starts in the window at world column n (rounded down to a multiple of kOwRebaseCols; any int32, ticket 107).
  // SMW_OW_GIVE=1: every player starts with 99 dirt in slot 0, 30 stone in slot 1 (ticket 039: enough for a bench)
  // and one of each power-up item in bag slots 8-10 (ticket 029). Debug, offline only: a joiner does not have the variable.
  // SMW_OW_GIVE=4: a copper sword, helm and vest, as a new player has for the first stronghold; 5: the same in nova.
  // 6: 5 with a hammer, for script 106; 7: in gold, BALANCE.md's kit for the seventh stronghold. 5 to 7 add 3 berry pies.
  // SMW_OW_EQUIP=N: every player starts wearing item N, a power-up or an accessory (debug, ticket 029), or with tool N in slot 0.
  // Script 18 starts a fresh world at a trader with enough money for any offer.
  bool trade_script = getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 18;
  int script = getenv("SMW_OW_SCRIPT") ? atoi(getenv("SMW_OW_SCRIPT")) : 0;
  if (script == 22 || (script == 25 && !getenv("SMW_OW_EQUIP")))
    OwInvAdd(&g_ow.inv[0], kOwItemCopperSword);
  if (getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 20) {
    OwInvAdd(&g_ow.inv[0], kOwItemHammer);
    OwInvAdd(&g_ow.inv[0], kOwItemBoomerang);
  }
  if (getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 21)
    OwInvAdd(&g_ow.inv[0], kOwItemBomb);
  if (script == 26) {
    OwInvAdd(&g_ow.inv[0], kOwItemCopperPick);
    for (int i = 0; i < kOwUpgradeBars; i++)
      OwInvAdd(&g_ow.inv[0], kOwIronBar);
    g_ow.coins[0] = 40;
  }
  if (trade_script || script == 167)
    g_ow.coins[0] = 150;
  if (getenv("SMW_OW_GIVE"))
    for (int p = 0; p < kOwPlayers; p++) {
      if (atoi(getenv("SMW_OW_GIVE")) == 3) {
        OwInv *inv = &g_ow.inv[p];
        for (int tier = 0; tier < 4; tier++) {
          OwInvAdd(inv, kOwItemCopperShovel + tier);
          OwInvAdd(inv, kOwItemCopperAxe + tier);
          OwInvAdd(inv, kOwItemCopperPick + tier);
        }
        const char *slot = getenv("SMW_OW_TOOL_SLOT");  // Script 16 comparison runs.
        if (slot && (unsigned)atoi(slot) < kOwHotbar)
          inv->selected = atoi(slot);
        continue;
      }
      if (atoi(getenv("SMW_OW_GIVE")) >= 4) {
        int give = atoi(getenv("SMW_OW_GIVE")), tier = give == 7 ? 3 : give >= 5 ? 4 : 0;
        g_ow.inv[p].item[0] = tier == 4 ? 72 : kOwItemCopperSword + tier, g_ow.inv[p].count[0] = 1;
        if (give >= 5) g_ow.inv[p].item[1] = 116, g_ow.inv[p].count[1] = 3;
        if (give == 6) g_ow.inv[p].item[2] = kOwItemHammer, g_ow.inv[p].count[2] = 1;
        g_ow.inv[p].helm = 76 + tier, g_ow.inv[p].vest = 81 + tier;
        continue;
      }
      g_ow.inv[p].item[0] = kOwDirt, g_ow.inv[p].count[0] = kOwMaxStack;
      g_ow.inv[p].item[1] = kOwStone, g_ow.inv[p].count[1] = 30;
      g_ow.inv[p].item[8] = kOwItemMushroom, g_ow.inv[p].count[8] = 1;
      g_ow.inv[p].item[9] = kOwItemCape, g_ow.inv[p].count[9] = 1;
      g_ow.inv[p].item[10] = kOwItemFlower, g_ow.inv[p].count[10] = 1;
      if (atoi(getenv("SMW_OW_GIVE")) == 2)  // Ticket 102: a gold pick in slot 0, to dig through ores (script 16).
        g_ow.inv[p].item[0] = 51, g_ow.inv[p].count[0] = 1;
    }
  {
    const char *equip = getenv("SMW_OW_EQUIP");
    for (int p = 0; equip && p < kOwPlayers; p++) {
      if (OwItem(atoi(equip))->kind == kKindTool)
        g_ow.inv[p].item[0] = (uint8_t)atoi(equip), g_ow.inv[p].count[0] = 1;
      else
        *(OwItem(atoi(equip))->kind == kKindAccessory ? &g_ow.inv[p].acc[0] : &g_ow.inv[p].equip) = (uint8_t)atoi(equip);
    }
  }
  // SMW_OW_ARMOR=n (debug, ticket 173): player p wears helm and vest n + p, 1 copper to 5 nova and round again.
  for (int p = 0; getenv("SMW_OW_ARMOR") && p < kOwPlayers; p++) {
    int tier = (atoi(getenv("SMW_OW_ARMOR")) + p + 4) % 5;
    g_ow.inv[p].helm = 76 + tier, g_ow.inv[p].vest = 81 + tier;
  }
  // SMW_OW_SPAM=n (debug, offline): n stone edits in far columns (ticket 107), made through the journal like a window flush;
  // the self-check then shows the snapshot size does not grow with the number of edits.
  if (getenv("SMW_OW_SPAM"))
    for (int i = 0; i < atoi(getenv("SMW_OW_SPAM")); i++)
      OwStoreSet(&g_ow.edits, 500000 + i / 100, 300 + i % 100, kOwStone);
  if (getenv("SMW_OW_X0"))
    g_ow.window_x0 = (int32_t)(strtol(getenv("SMW_OW_X0"), NULL, 10) & ~(long)(kOwRebaseCols - 1));
  g_ow.spawn_x = g_ow.window_x0 + 16;
  // Players start beside the first village with 3 berries, and the strongholds stand around it. A saved world replaces all of this.
  // The debug scripts keep the old start at column 16. SMW_OW_START=1 or 0 (debug) chooses for them.
  if (getenv("SMW_OW_START") ? atoi(getenv("SMW_OW_START")) : !script) {
    for (int f = 0; f < OwFortCount(); f++) {
      g_ow.forts.place[f] = OwFortChoose(g_ow.seed, f, NULL, true);
      OwFortSetPlaces(g_ow.forts.place);
    }
    OwWorldForget();
    for (int p = 0; p < kOwPlayers; p++)
      for (int i = 0; i < 3; i++) OwInvAdd(&g_ow.inv[p], 110);
    if (!getenv("SMW_OW_X0")) {
      g_ow.spawn_x = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16)).left - 2;
      g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    }
  }
  // Slope exercise: seed 1234 has a meadow rising east at (118,119).
  if (script == 294 && OwSlopesEnabled()) g_ow.spawn_x = g_ow.window_x0 == -896 ? -515 : 115;
  // Ticket 268. SMW_OW_LESSON=n (debug) starts everybody at that step.
  memset(g_ow.lesson, getenv("SMW_OW_LESSON") ? atoi(getenv("SMW_OW_LESSON")) % kLessons : g_ow.rules && !script, sizeof(g_ow.lesson));
  // Ticket 237: in a new world the first village starts with two people. A loaded world brings its own.
  g_ow.settle = (OwSettle){0};
  if (g_ow.rules) {
    OwVillage v = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16));
    g_ow.settle = (OwSettle){.left = v.left, .here = OwSettleStart(IntMin(v.count, 5))};
  }
  bool settle = getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 19;
  OwVillage outpost = {0};
  if (getenv("SMW_OW_FINDOUTPOST") && atoi(getenv("SMW_OW_FINDOUTPOST")))
    outpost = OwNearestOutpost(g_ow.seed, g_ow.spawn_x);
  // SMW_OW_FINDBIOME uses spawn table ids, including 14 (desert) and 15 (snow).
  // SMW_OW_FINDROW=n lands n rows below a pocket cell's top.
  const char *find = getenv("SMW_OW_FINDBIOME");
  int biome = find ? atoi(find) : -1, biome_row = 0;
  if (find && OwFindBiome(biome, g_ow.spawn_x, getenv("SMW_OW_FINDROW") ? atoi(getenv("SMW_OW_FINDROW")) : 30, &g_ow.spawn_x, &biome_row)) {
    g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    printf("ow biome %d: spawn column %d row %d\n", biome, g_ow.spawn_x, biome_row);
  }
  // SMW_OW_FINDFORT=n (debug, ticket 082) starts on the apron of the nth stronghold in the table, under its shaft; n.r at the lantern
  // or the start of its room r (089c).
  int fort = 0, fort_room = 0;
  if (getenv("SMW_OW_FINDFORT")) sscanf(getenv("SMW_OW_FINDFORT"), "%d.%d", &fort, &fort_room);
  if (fort > 0 && fort <= OwFortCount()) {
    const OwFortSite *s = OwFortSiteAt(g_ow.seed, fort - 1);
    g_ow.spawn_x = s->stump;
    g_ow.window_x0 = (s->stump & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    biome_row = s->y + OwFortDefAt(fort - 1)->entry + 1;
    const OwFortPart *p = OwFortDefAt(fort - 1)->parts;
    for (int i = OwFortDefAt(fort - 1)->room[OwFortDefAt(fort - 1)->rooms - 1].first + OwFortDefAt(fort - 1)->room[OwFortDefAt(fort - 1)->rooms - 1].count; fort_room > 0 && i--; p++)
      if ((p->kind == kFortLantern || p->kind == kFortStart || p->kind == kFortBell) && OwFortRoomAt(fort - 1, p->x, p->y) == fort_room) {
        g_ow.spawn_x = s->x + p->x, biome_row = s->y + p->y + 1;
        g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
      }
      else if (p->kind == kFortLantern && OwFortRoomAt(fort - 1, p->x, p->y) < fort_room)
        g_ow.forts.save[fort - 1].checkpoint = OwFortRoomAt(fort - 1, p->x, p->y);  // Its players have been there.
    printf("ow fort %d: at %d,%d, stump column %d, ground row %d\n", fort, s->x, s->y, s->stump, s->ground);
  }
  int egg_x, egg_y;
  if (script == 178 && OwEggChest(g_ow.seed, &egg_x, &egg_y)) {  // Ticket 171a: beside the first egg.
    g_ow.spawn_x = egg_x - 1;
    g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    biome_row = egg_y + 1;
  }
  if (outpost.count) {
    g_ow.spawn_x = outpost.houses[0].left + 2;
    g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    printf("ow outpost: spawn column %d floor %d huts %d\n", g_ow.spawn_x, outpost.floor, outpost.count);
  } else if (settle || trade_script || (script >= 50 && script <= 53) || script == 27 || script == 26 || (getenv("SMW_OW_FINDVILLAGE") && atoi(getenv("SMW_OW_FINDVILLAGE")))) {
    g_ow.spawn_x = OwNearestVillageStart(g_ow.seed, g_ow.spawn_x);
    if (script == 27) {
      OwVillage v = OwVillageAt(g_ow.seed, g_ow.spawn_x);
      for (int i = 0; i < v.count; i++) {
        int x = v.houses[i].right - 3;
        if (OwGenTile(g_ow.seed, x, v.floor - 1) == kOwChest) {
          g_ow.spawn_x = x - 1;
          break;
        }
      }
    }
    if (script == 26) {
      OwVillage v = OwVillageAt(g_ow.seed, g_ow.spawn_x);
      g_ow.spawn_x = v.houses[1].left + 2;
    }
    if (script >= 50 && script <= 53) {  // Ticket 160: the trader's favourite in slot 0, a sword, a boomerang, bombs and money.
      OwVillage v = OwVillageAt(g_ow.seed, g_ow.spawn_x);
      OwPersona who = OwPersonaOf(g_ow.seed, v.left, 0, v.count > 5 ? 5 : v.count, 0);
      for (int p = 0; p < kOwPlayers; p++) {
        for (int i = 0; i < 20; i++) OwInvAdd(&g_ow.inv[p], who.likes);
        g_ow.inv[p].item[1] = kOwItemCopperSword, g_ow.inv[p].count[1] = 1;
        g_ow.inv[p].item[2] = kOwItemBoomerang, g_ow.inv[p].count[2] = 1;
        g_ow.inv[p].item[3] = kOwItemBomb, g_ow.inv[p].count[3] = 5;
        g_ow.coins[p] = 500;
      }
    }
    if (settle) {
      OwVillage v = OwVillageAt(g_ow.seed, g_ow.spawn_x);
      for (int x = v.left + 600; v.count < 4 && OwInWorld(x + 24); x += 600)
        v = OwVillageAt(g_ow.seed, x + 24);
      if (v.count >= 4) g_ow.spawn_x = v.houses[3].left + 2;
    }
    g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    printf("ow village: spawn column %d\n", g_ow.spawn_x);
  }
  g_ow.window_y0 = biome_row ? biome_row - 16 : outpost.count ? outpost.floor - 16 : (uint16_t)OwStartY0(g_ow.seed, g_ow.spawn_x);  // Ticket 102: the surface lands on table row 16.
  for (int p = 0; p < kOwPlayers; p++)  // Every player starts at full HP, before a saved world could replace anything.
    OwHpFill(&g_ow.hp[p]);
  OwSaveBoot();  // A saved world replaces the above (window, edits, inventories, Mario's position, the clock).
  fprintf(stderr, "ow rules %d ground %s\n", g_ow.rules, OwSlopesWanted() ? "slopes" : "steps");
  for (int i = 0; i < kOwRecipeCount; i++)
    if (kOwRecipes[i].out == kOwBench)
      for (int p = 0; p < kOwPlayers; p++) g_ow.inv[p].rcursor = i;
  OwFortBoot();
  if (script == 168 || script == 174) {
    g_ow.spawn_x = OwWellInRegion(g_ow.seed, OwSurfaceRegion(g_ow.seed, 16)) - 1;
    g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    g_ow.window_y0 = OwStartY0(g_ow.seed, g_ow.spawn_x);
  }
  if (script == 54) {  // A level field, a bed and a pot. Both peers use this setup.
    int x = g_ow.spawn_x, y = g_ow.window_y0 + 16;
    for (int i = -6; i <= 6; i++)
      for (int j = -4; j <= 0; j++)
        OwStoreSet(&g_ow.edits, x + i, y + j, j ? kMatAir : kMatDirt);
    OwStoreSet(&g_ow.edits, x, y - 1, kMatBed);
    OwStoreSet(&g_ow.edits, x - 4, y - 1, kMatPot);
    g_ow.clock = 24000;
    for (int p = 0; p < kOwPlayers; p++) {
      g_ow.inv[p] = (OwInv){.item = {86, 112, 87, 121}, .count = {1, 1, 1, 1}};
      g_ow.hp[p].hp = 8;
    }
  }
  if (script == 148) {  // Two columns off a village's left edge.
    g_ow.spawn_x = OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, g_ow.spawn_x)).left - 2;
    g_ow.window_x0 = (g_ow.spawn_x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
    g_ow.window_y0 = OwStartY0(g_ow.seed, g_ow.spawn_x);
    printf("ow village: left edge %d, column %d in the window\n", g_ow.spawn_x + 2, g_ow.spawn_x + 2 - g_ow.window_x0);
  }
  if (getenv("SMW_OW_CLOAK")) g_ow.inv[0].acc[0] = kOwItemEmberCloak;  // SMW_OW_CLOAK=1 (debug, on every side online): one for the first player only.
  if (script >= 180 && script <= 183) {  // Ticket 087f: a pool of lava, and an ember cloak for everyone but the second player.
    for (int i = -12; i <= 32; i++)
      for (int j = 4; j < 22; j++)
        OwStoreSet(&g_ow.edits, g_ow.spawn_x + i, g_ow.window_y0 + j, j < 16 ? kMatAir : i >= 5 && i <= 20 && j < 19 ? kMatLava : kMatStone);
    for (int p = 0; p < kOwPlayers; p++)
      if (p != 1) g_ow.inv[p].acc[0] = kOwItemEmberCloak;
  }
  if (script == 186) {  // A rope that ends a cell above the floor, and more of it to place.
    for (int i = -4; i <= 12; i++)
      for (int j = 4; j < 18; j++)
        OwStoreSet(&g_ow.edits, g_ow.spawn_x + i, g_ow.window_y0 + j, j >= 16 || (j == 5 && i >= 4) ? kMatStone : j > 5 && j < 15 && i == 4 ? kMatRope : kMatAir);
    for (int p = 0; p < kOwPlayers; p++) g_ow.inv[p].item[0] = kMatRope, g_ow.inv[p].count[0] = 20;
  }
  if (script == 188 || script == 189) {  // Ticket 190: a room of each wall to the right, and things to put walls behind on the left. 189: with a trowel. SMW_OW_WALLS=1: walls everywhere, to time.
    for (int i = -14; i <= 46; i++)
      for (int j = 0; j < 22; j++) {
        OwStoreSet(&g_ow.edits, g_ow.spawn_x + i, g_ow.window_y0 + j, j < 16 ? kMatAir : kMatStone);
        if (getenv("SMW_OW_WALLS")) OwWallSet(&g_ow.edits, g_ow.spawn_x + i, g_ow.window_y0 + j, 145);
      }
    for (int k = 0; k < 6; k++)
      for (int i = 0; i < 7; i++)
        for (int j = 10; j < 16; j++) {
          static const uint8_t blocks[] = {kMatPlank, kMatStone, kMatBrick, kMatStoneBrick, kMatSand, kMatPlank};
          int x = g_ow.spawn_x + 5 + 7 * k + i, y = g_ow.window_y0 + j;
          uint8_t tile = j == 10 || (i == 6 && j < 14) ? blocks[k] : j == 15 && i == 1 ? kMatBed : j == 15 && i == 4 ? kMatBench : j == 12 && i == 2 ? kMatLamp : j == 12 && i == 4 ? kOwTorch : 0;
          if (tile) OwStoreSet(&g_ow.edits, x, y, tile);
          OwWallSet(&g_ow.edits, x, y, k ? kOwItemStoneWall + k - 1 : 54);
        }
    static const int8_t things[][3] = {{-3, 15, kMatBed}, {-2, 13, kMatLamp}, {2, 15, kMatStone}, {-6, 15, kMatChest}};
    for (int i = 0; i < 4; i++)
      OwStoreSet(&g_ow.edits, g_ow.spawn_x + things[i][0], g_ow.window_y0 + things[i][1], things[i][2]);
    for (int p = 0; p < kOwPlayers; p++)
      g_ow.inv[p] = (OwInv){.item = {54, kOwItemHammer, kOwItemBomb, kOwItemStoneWall, script == 189 ? kOwItemTrowel : 0}, .count = {20, 1, 5, 20, script == 189}};
  }
  if ((script >= 195 && script <= 198) || (script >= 223 && script <= 239) || script == 241 || script == 243) {  // Ticket 190: a house for a town's banner to know, one without a light and one without a roof. Player one has the banner. 196-198: three good houses.
    static const char *const art[] = {"#######", "#..i..#", "D.....#", "DB...C#", "#######"};
    static const uint8_t mats[] = {kMatPlank, kMatStoneBrick, kMatBrick}, walls[] = {54, kOwItemStoneWall, 147};
    for (int i = -60; i <= 60; i++)
      for (int j = 0; j < 22; j++)
        OwStoreSet(&g_ow.edits, g_ow.spawn_x + i, g_ow.window_y0 + j, j < 16 ? kMatAir : kMatStone);
    for (int k = 0; k < 3; k++)
      for (int j = 0; j < 5; j++)
        for (int i = 0; i < 7; i++) {
          int x = g_ow.spawn_x + 6 + 9 * k + i, y = g_ow.window_y0 + 12 + j;
          char c = art[j][i];
          OwStoreSet(&g_ow.edits, x, y, script == 195 && k == 2 && !j && i == 3 ? kMatAir : c == '#' ? mats[k] : c == 'D' ? kMatDoor : c == 'B' ? kMatBed : c == 'C' ? kMatBench : c == 'i' && (k != 1 || script > 195) ? kOwTorch : kMatAir);
          if (c != '#' && c != 'D') OwWallSet(&g_ow.edits, x, y, walls[k]);
        }
    for (int p = 0; p < kOwPlayers; p++) g_ow.inv[p] = (OwInv){.item = {p ? 0 : kMatBanner, kOwItemHammer, kMatBanner}, .count = {!p, 1, 1}};
    for (int p = 0; script > 195 && p < kOwPlayers; p++) g_ow.coins[p] = 500;
    if (script >= 223) OwWorkBoot(script);
    else if (script >= 197) {  // The town is there already. 197: a guide in the first village is a friend. 198: ready for a raid.
      OwStoreSet(&g_ow.edits, g_ow.spawn_x + 3, g_ow.window_y0 + 15, kMatBanner);
      OwTownAdd(&g_ow.towns, g_ow.spawn_x + 3, g_ow.window_y0 + 15, 0);
      OwFolkWarm(OwFolkGet(&g_ow.folks, OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16)).left, kNpcGuide), 0, 60);
      for (int p = 0; (script == 198 || script == 241 || script == 243) && p < kOwPlayers; p++) g_ow.inv[p] = (OwInv){.item = {72}, .count = {1}, .equip = kOwItemFlower};
    }
  }
  if (script >= 240 && script <= 243) {  // Ticket 088c: whoever lived in the first house died on the first day.
    OwVillage v = OwVillageAt(g_ow.seed, g_ow.spawn_x);
    int32_t left = script & 1 ? g_ow.spawn_x + 3 - kTownReach : v.left;
    OwFolkGet(&g_ow.folks, left, 0)->died = 1;
    if (script & 1)
      g_ow.towns.site[0].home[0] = (OwResident){.from = left, .bed_x = g_ow.spawn_x + 7, .bed_y = g_ow.window_y0 + 15, .door_x = g_ow.spawn_x + 6,
                                                .floor = g_ow.window_y0 + 16, .gen = 1, .count = kTownHomes, .state = kHomeLived};
    for (int p = 0; p < kOwPlayers; p++) g_ow.inv[p] = (OwInv){.item = {72, 116}, .count = {1, 3}, .equip = kOwItemFlower};
  }
  if (script == 187) {  // Travel pipes far away and deep down, and two to build. SMW_OW_ONEPIPE=1: only the far one.
    for (int k = 0; k < (getenv("SMW_OW_ONEPIPE") ? 1 : 2); k++) {
      int x = g_ow.spawn_x + (k ? 40 : 3000), y = OwSurface2(g_ow.seed, x) + (k ? 60 : 0);
      for (int i = -3; i <= 4; i++)
        for (int j = -7; j <= 0; j++)
          OwStoreSet(&g_ow.edits, x + i, y + j, !j ? kMatStone : j >= -2 && (i == 0 || i == 1) ? kMatPipe : kMatAir);
      OwPipeAdd(&g_ow.wells, x, y - 2);
    }
    for (int p = 0; p < kOwPlayers; p++) g_ow.inv[p].item[0] = kOwItemPipe, g_ow.inv[p].count[0] = 2;
  }
  if (script >= 145 && script <= 147) {  // Ticket 087d, for a wide glove: things people made, ores and stone to the right, soils to the left. 146: at the world's top, 147: at its bottom.
    static const uint8_t kWall[3][7] = {  // The last three rows above the floor, columns -4 to -2 and 2 to 4.
      {kMatFurnace, kMatSand, kMatGlass, 0, kMatChest, kMatStone, kMatNova},
      {kMatPlank, kMatDirt, kMatAir, 0, kMatAir, kMatStone, kMatDoor},
      {kMatGrass, kMatStone, kMatClay, 0, kMatBed, kMatCopper, kMatIron},
    };
    int x = g_ow.spawn_x, row = script == 146 ? 5 : script == 147 ? kOwWindowH - 4 : 16;
    if (script > 145) g_ow.window_y0 = script == 146 ? 0 : kOwWorldRows - kOwWindowH;
    for (int i = -6; i <= 6; i++)
      for (int j = 0; j < kOwWindowH; j++) {
        int k = script == 146 ? j : j - row + 3, c = i < -1 ? i + 4 : i > 1 ? i + 2 : -1;
        if (j > row + 3 && script != 147) break;
        OwStoreSet(&g_ow.edits, x + i, g_ow.window_y0 + j, j >= row ? kMatStone : k >= 0 && k < 3 && c >= 0 && c < 7 ? kWall[k][c] : !i && script == 146 && j == 4 ? kMatBed : kMatAir);
      }
    for (int p = 0; p < kOwPlayers; p++)
      g_ow.inv[p] = (OwInv){.item = {kOwItemCopperPick, kOwItemCopperShovel, 51}, .count = {1, 1, 1}, .acc = {kOwItemWideGlove}};
    if (script == 146) g_ow.beds.x[0] = x, g_ow.beds.y[0] = 5, g_ow.beds.valid[0] = 1;  // Nobody can start this far up: the fall ends in this bed, with the camera in place.
  }
  OwYoshiBoot();
  const char *box = getenv("SMW_OW_CASTLESTONE");
  if (box) CastleBox(box);
  if (getenv("SMW_OW_BOSS") && atoi(getenv("SMW_OW_BOSS"))) BossRoom();
  const char *arena = getenv("SMW_OW_ARENA");
  if (arena) ArenaRoom(!strcmp(arena, "iggy") ? kOwBossIggy : !strcmp(arena, "morton") ? kOwBossMorton :
                       !strcmp(arena, "ludwig") ? kOwBossLudwig : !strcmp(arena, "roy") ? kOwBossRoy : !strcmp(arena, "wendy") ? kOwBossWendy :
                       !strcmp(arena, "larry") ? kOwBossLarry : !strcmp(arena, "bowser") ? kOwBossBowser : kOwBossLemmy);
  const char *keys = getenv("SMW_OW_KEYS");
  if (keys) {
    unsigned mask = strtoul(keys, NULL, 0);
    for (int n = 1; n <= kOwBowser; n++)  // 0xff: the gate too. 0x1ff: and Bowser.
      if (mask >> (n - 1) & 1) {
        // Scripted solo runs can start with the life heart from each earlier vault.
        if (OwStoryGiveKey(0, n) && script && n <= 7 && getenv("SMW_OW_VAULT_HEARTS"))
          OwHpGrow(&g_ow.hp[0]);
      }
  }
  // SMW_OW_WINY0=n puts the window at world row n (debug, ticket 102): look at the deep world before the vertical
  // re-base (103) exists. It wins over a save; online both machines must set it the same, or neither.
  if (getenv("SMW_OW_WINY0")) {
    int y0 = atoi(getenv("SMW_OW_WINY0"));
    g_ow.window_y0 = (uint16_t)(y0 < 0 ? 0 : y0 > kOwWorldRows - kOwWindowH ? kOwWorldRows - kOwWindowH : y0);
  }
  // SMW_OW_CLOCK=N starts the day/night clock at frame N (debug, ticket 049), so night can be
  // tested without waiting 6 minutes; it wins over a saved clock, like the other debug
  // variables. A joiner does not have the variable; online runs set it the same on both
  // machines or not at all.
  if (getenv("SMW_OW_CLOCK"))
    g_ow.clock = (uint32_t)strtol(getenv("SMW_OW_CLOCK"), NULL, 10);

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

  // Music: with the intro flag set and flag_show_player_start set, HandleSPCUploads_008134
  // and the music tail of 0096D5 both skip the level - so do here what they would have:
  // upload the level music bank and clear the mute the player-select state left in
  // io_music_ch1 (a normal level entry ends with io_music_ch1 = 0).
  HandleSPCUploads_StrtSPCMscUpld(kSpcLevelMusicBank);
  OwMusicReset();
  io_music_ch1 = 0;
  OwLoadStockLevel(kOwBootLevel);
  OwSaveBootDone();
}

void OwLoadStockLevel(int level) {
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
  misc_intro_level_flag = level < 0x25 ? level : level + 0x24;  // LoadLevel takes the 0x24 off again.
  ow_level_number_lo = kOwBootLevel;  // Downstream code (tile settings, exit handling) reads it.
  // 0096D5 is the body of mode 17 and ends with ++misc_game_mode, so enter it as mode 17
  // (the stock flow gets there by incrementing through the mode table; SmwVectorReset left
  // the mode at 0). 0096D5 then continues into 18 PrepareLevel -> 19 fade -> 20 in-level.
  // The stock overworld-to-level path starts the mosaic fade-in at its largest size (smw_00.c sets -16 before mode
  // 16); this boot skips it, so the fade began at 0, wrapped, and ended at size 2 instead of 1: the whole open world
  // was drawn with a 2x2 mosaic on layers 1 and 2, which shimmered as the camera moved.
  mirror_mosaic_size_and_bgenable = 0xf0;
  misc_game_mode = 17;
  GameMode11_LoadSublevel_0096D5();
}

// SMW_OW_WALK=1 (one player, offline): the local pad is scripted to walk right to world column 2000, then back to
// column 16, digging down at columns 100, 700 and 1500 on the way out with a fresh Y press and hold (ticket 037).
// It prints whether each hole is still there when
// it passes it again and at the end, then exits. It only reads game state and returns pad bits, like a player would,
// so the self-check and rollback replay the pad it produced.
bool OwWalkPad(uint32_t *pad) {
  static const int kHoles[3] = {100, 700, 1500};
  static int enabled = -1, dir = 1, dig, hole = -1, hx[3], hy[3], dug[3], seen[3];
  static uint32_t tick;
  if (enabled < 0)
    enabled = getenv("SMW_OW_WALK") != NULL;
  if (!enabled)
    return false;
  *pad = 0;
  if (!g_ow.booted || misc_game_mode != 20)
    return true;
  uint32_t f = tick++;
  int wx = g_ow.window_x0 + (((int16)player_xpos + 8) >> 4);
  if (f % 1200 == 0)
    printf("ow walk: tick %u column %d x0 %d\n", f, wx, g_ow.window_x0);
  if (dir > 0 && wx >= 2000)
    dir = -1;
  for (int i = 0; i < 3; i++) {
    if (dir > 0 && !dug[i] && !dig && wx >= kHoles[i] && !player_in_air_flag) {
      dig = 30;  // Stand still for 24 frames, then press Y for the mine.
      hole = i;
    }
    if (dir < 0 && dug[i] && !seen[i] && wx <= hx[i] + 4) {
      seen[i] = 1;
      printf("ow walk: tick %u hole %d (column %d, row %d) on the way back: %s\n", f, i, hx[i], hy[i], OwTileAt(hx[i], hy[i]) == kOwAir ? "there" : "MISSING");
    }
  }
  *pad = (dir > 0 ? 0x80 : 0x40) | (f % 40 < 16 ? 0x1 : 0);  // Walk, run, jump in bursts (no break: the mine below needs a fresh press edge).
  if (dig) {
    *pad = 0;
    if (dig > 24)
      *pad = 0;  // Stand still: the fresh press below is a new edge.
    else
      *pad = 0x20 | kPadBreak;  // Down + break held: the fresh press starts the mine and the hold runs it to its end.
    if (dig == 6) {
      hx[hole] = wx;
      hy[hole] = ((int16)player_ypos + 32) >> 4;
    }
    if (!--dig) {
      dug[hole] = 1;
      printf("ow walk: tick %u dug hole %d (column %d, row %d): %s now\n", f, hole, hx[hole], hy[hole], OwTileAt(hx[hole], hy[hole]) == kOwAir ? "air" : "solid");
    }
  }
  if (dir < 0 && wx <= 18) {
    printf("ow walk: done, tick %u\n", f);
    for (int i = 0; i < 3; i++)
      printf("ow walk: hole %d (column %d, row %d): %s\n", i, hx[i], hy[i], OwTileAt(hx[i], hy[i]) == kOwAir ? "there" : "MISSING");
    fflush(stdout);
    exit(0);
  }
  fflush(stdout);
  return true;
}

// SMW_OW_LOG=1: log every open-world hit (see OwPlayerHurt).
static bool OwHurtLog(void) {
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_LOG") != NULL;
  return enabled;
}

// Shared by DamagePlayer_Hurt and blasts, with the hit player loaded. Keep the
// stock invulnerability guard and apply armor before taking HP. Skip the stock
// hurt animation because its sprite lock would freeze every player.
static void Hurt(int damage, bool lava);
void OwPlayerHurt(int damage) {
  Hurt(damage, false);
}
void OwPlayerBurnt(int damage) {
  Hurt(g_ow.farm.meals[OwZonePlayer(SmwPlayerCtxLoaded())].frost || OwWears(&g_ow.inv[SmwPlayerCtxLoaded()], kOwItemFrostCharm) ? damage / 2 : damage, true);
}

// Ticket 089a: once a day a deadly hit leaves whoever wears a last light at 6 HP. The day is the player's, not the item's:
// taking it off, or a second one, brings nothing back. All damage counts, lava too: it burns twice a second, so there is time to get
// out and no way to be stuck. Pits and being crushed kill outright (OwRespawn): there is no place left to stand.
bool OwLastLight(int slot) {
  uint32_t *day = &g_ow.story.light_day[OwZonePlayer(slot)], today = g_ow.clock / kOwDayFrames + 1;
  if (*day == today || !OwWears(&g_ow.inv[slot], kOwItemLastLight)) return false;
  *day = today;
  g_ow.hp[slot].hp = 6;
  if (OwHurtLog())
    printf("ow last light f%u p%d saved\n", g_ow.clock, OwZonePlayer(slot)), fflush(stdout);
  return true;
}

static void ClosePack(int slot) {
  OwInv *v = &g_ow.inv[slot];
  OwMapCursor *map = &g_ow.map.cursor[OwZonePlayer(slot)];
  if (v->open || map->open) v->quiet = 1;
  v->open = 0;
  *map = (OwMapCursor){0};
  OwPackCancel(&g_ow.acts[slot].pack);
}

// Ticket 274: nothing holds them any more, whatever they were reading, riding or asleep in. The player is loaded.
void OwLetGo(int slot) {
  int player = OwZonePlayer(slot);
  OwActs *a = &g_ow.acts[slot];
  ClosePack(slot);
  OwMineCancel(slot);
  OwYoshiLeave(slot);
  OwCarryLost(slot);
  g_ow.dialogue.player[player] = (OwTalk){0};
  g_ow.chests.menu[player] = (OwChestMenu){0};
  g_ow.well_menu[player] = (OwWellMenu){0};
  g_ow.forts.warp[player] = (OwFortWarp){0};
  g_ow.forts.rode[player] = g_ow.sleeping[player] = a->bed_question = 0;
  if (g_ow.respawn_who == slot + 1) g_ow.respawn_who = 0;
  a->fall_from = a->drop_frames = 0;
  a->used |= kOwActButtons;  // What is held now must not act where they come out.
  io_controller_press1 = io_controller_press2 = 0;
  player_xspeed = player_yspeed = player_current_state = player_climbing_flag = 0;
  player_carrying_something_flag1 = player_carrying_something_flag2 = timer_stun_player = 0;
  timer_player_hurt = 127;
}

// Only a deliberate close takes an item out to play. Damage and tab changes cancel.
static void LeavePack(int slot) {
  OwInv *v = &g_ow.inv[slot];
  if (v->open && !v->page) OwPackHold(v, &g_ow.acts[slot].pack);
  ClosePack(slot);
}

// A world that opens for several puts them all beside the first one, maybe inside the ground, before each gets their saved
// place (RestorePlayers). Nothing may happen to them until then.
static bool Arriving(void) { return g_ow_zones && g_simultaneous_coop && !OwZonesReady(); }

static void Hurt(int damage, bool lava) {
  if (Arriving())
    return;
  if (player_current_state || timer_end_level || timer_star_power || timer_player_hurt)
    return;
  int p = SmwPlayerCtxLoaded();
  if (OwBossShield(p))
    return;
  OwMineCancel(p);
  ClosePack(p);
  g_ow.hp[p].armor = lava ? 0 : OwArmor(&g_ow.inv[p]) + !!g_ow.farm.meals[OwZonePlayer(p)].armor;
  bool dead = OwHpDamage(&g_ow.hp[p], damage) && !OwLastLight(p);
  if (OwHurtLog())
    printf("ow hurt p%d hp=%d\n", p, g_ow.hp[p].hp), fflush(stdout);
  if (dead) {
    if (player_riding_yoshi_flag && sprites_yoshi_slot_index)  // Else the rider would come back sunk into the floor.
      spr_table00c2[sprites_yoshi_slot_index - 1] = 0, player_riding_yoshi_flag = 0;
    DamagePlayer_Kill();
  } else {
    io_sound_ch1 = 4;
    timer_player_hurt = 127;
    if (g_ow.acts[p].carry) g_ow.acts[p].carry |= kOwCarryDrop;
  }
}

// Ticket 133: respawn at the player's bed point (OwRespawn has checked the bed tile is still a bed).
// Like a claimed house, a distant bed gets its own window; the player stands on the bed's floor row.
static void OwReturnBed(int player) {
  int x = g_ow.beds.x[player], floor = g_ow.beds.y[player];
  bool fort = OwFortWarpCell(player, &x, &floor);  // Or to where a stronghold sends them (ticket 082).
  OwWellMenu *well = &g_ow.well_menu[player];
  bool travel = well->pending, pipe = travel && well->pipe, spot = well->pipe == 2;  // 2: sent there by the command prompt.
  if (travel) {
    x = well->target;
    floor = pipe ? well->target_y : OwSurface2(g_ow.seed, x);
    *well = (OwWellMenu){0};
  }
  bool first = !travel && !fort && !OwBedOpen(player);  // Ticket 221: nowhere of their own, so where the world began.
  if (first) x = g_ow.spawn_x, floor = OwSurface2(g_ow.seed, x);
  bool reload = x < g_ow.window_x0 || x >= g_ow.window_x0 + kOwWindowW ||
                floor < g_ow.window_y0 + 3 || floor >= g_ow.window_y0 + kOwWindowH - 4;
  if (reload) {
    if (!g_ow_zones) OwFlushWindow();  // Zones already journal each edit.
    // A placed bed can be far below the surface. Center on its saved floor.
    int y0 = floor - 16;
    g_ow.window_y0 = y0 < 0 ? 0 : y0 > kOwWorldRows - kOwWindowH ? kOwWorldRows - kOwWindowH : y0;
    OwLoadWindow((x & ~(kOwRebaseCols - 1)) - kOwRebaseCols);
    for (int k = 0; k < 12; k++)
      spr_current_status[k] = g_ow.spr_hp[k] = 0;
  }
  if (first) {  // Someone may have dug or built there: the nearest column with a floor near the surface and room on it.
    int sx = x, sy = floor;
    bool found = false;
    for (int d = 0; d <= 24 && !found; d++)
      for (int s = -1; s <= 1 && !found; s += 2)
        for (int y = sy - 8; y <= sy + 8 && !found; y++) {
          int c = sx + s * d - g_ow.window_x0, r = y - g_ow.window_y0;
          if (c >= 0 && c < kOwWindowW && r >= 2 && r < kOwWindowH && !OwPassable(OwTileAt(sx + s * d, r)) &&
              OwPassable(OwTileAt(sx + s * d, r - 1)) && OwPassable(OwTileAt(sx + s * d, r - 2)))
            x = sx + s * d, floor = y, found = true;
        }
  }
  int row = floor - g_ow.window_y0;
  player_xpos = player_current_xpos = (x - g_ow.window_x0) * 16 + (pipe && !spot ? 8 : 0);
  player_ypos = player_current_ypos = row * 16 - (player_riding_yoshi_flag ? 48 : 32);  // A rider's feet are lower: else they'd be stuck in the floor.
  if (reload || g_ow_zones || !g_simultaneous_coop) {
    mirror_current_layer1_xpos = misc_layer1_pos[0].x = player_xpos > 128 ? player_xpos - 128 : 0;
    mirror_current_layer1_ypos = misc_layer1_pos[0].y = player_ypos > 112 ? player_ypos - 112 : 0;
    InitializeLevelLayer1And2Tilemaps();
  }
  if (OwHurtLog())
    printf("ow respawn p%d %s at %d,%d\n", player, spot ? "prompt" : pipe ? "pipe" : travel ? "well" : fort ? "stronghold" : first ? "spawn" : "bed", x, floor), fflush(stdout);
}

// Keep a nearby death in the current window. A distant home gets its own
// window between frames, after the zone has separated the returning player.
void OwReturnHome(int player) {
  if (g_ow.well_menu[player].pending || g_ow.forts.warp[player].fort || OwBedOpen(player) || !OwHomeOpen(player)) {
    OwReturnBed(player);
    return;
  }
  OwVillage v = OwVillageAt(g_ow.seed, g_ow.claims.left[player]);
  OwHouse h = v.houses[g_ow.claims.house[player] - 1];
  int x = h.left + (h.right - h.left) / 2;
  bool reload = h.left < g_ow.window_x0 || h.right >= g_ow.window_x0 + kOwWindowW ||
                v.floor < g_ow.window_y0 + 3 || v.floor >= g_ow.window_y0 + kOwWindowH - 4;
  if (reload) {
    if (!g_ow_zones) OwFlushWindow();  // Zones already journal each edit.
    g_ow.window_y0 = OwStartY0(g_ow.seed, x);
    OwLoadWindow((x & ~(kOwRebaseCols - 1)) - kOwRebaseCols);
    for (int k = 0; k < 12; k++)
      spr_current_status[k] = g_ow.spr_hp[k] = 0;
  }
  int row = v.floor - g_ow.window_y0;
  // Prefer the centre, skipping holes and blocks placed over the floor.
  int best = kOwHousePitch, col = x;
  for (int c = h.left; c <= h.right; c++)
    if (abs(c - x) < best && !OwPassable(OwTileAt(c, row)) &&
        OwPassable(OwTileAt(c, row - 1)) && OwPassable(OwTileAt(c, row - 2)))
      best = abs(c - x), col = c;
  player_xpos = player_current_xpos = (col - g_ow.window_x0) * 16;
  player_ypos = player_current_ypos = row * 16 - (player_riding_yoshi_flag ? 48 : 32);
  if (reload || g_ow_zones || !g_simultaneous_coop) {
    mirror_current_layer1_xpos = misc_layer1_pos[0].x = player_xpos > 128 ? player_xpos - 128 : 0;
    mirror_current_layer1_ypos = misc_layer1_pos[0].y = player_ypos > 112 ? player_ypos - 112 : 0;
    InitializeLevelLayer1And2Tilemaps();
  }
  if (getenv("SMW_OW_LOG"))
    printf("ow respawn p%d home house %d at %d,%d\n", player, g_ow.claims.house[player] - 1, col, v.floor), fflush(stdout);
}

// Open-world deaths (ticket 027): with the dying player loaded, put it back at the spawn point instead of
// ending the level. g_ow.spawn_x is the world column of the start position (set in OwBoot); when it is not
// inside the current window, respawn at the window column nearest to it. From there, search outward
// (t, t+1, t-1, t+2, ...) for the first column with a solid tile and stand the player on top of that
// column's topmost solid tile, like OwSpawnPlayer does. Full HP, no speed, and the hurt timer's
// invulnerability. Called from DamagePlayer_PitFall, so every death (HP 0, pit, crush) lands here.
// Straight down from world cell (x, y) to the ground, unless lava or the window's end comes first.
static bool SatchelLands(int x, int *y) {
  for (int row = *y - g_ow.window_y0; row >= 0 && row < kOwWindowH - 1; row++) {
    int here = OwTileAt(x, row), below = OwTileAt(x, row + 1);
    if (here == kOwLava || here == kMatSpikes || !OwPassable(here)) return false;
    if (!OwPassable(below) || OwOneWay(below)) {
      *y = row + g_ow.window_y0;
      return true;
    }
  }
  return false;
}

// A satchel lies on the ground, where someone can walk to it: below, or beside the lava that took its owner.
static void SettleSatchel(int *x, int *y) {
  int top = IntMax(0, IntMin(kOwWindowH - 2, *y - g_ow.window_y0));
  while (top > 0 && OwTileAt(*x, top) == kOwLava) top--;
  for (int up = 0; up < 24 && up <= top; up += 4)  // Higher up where nothing near is in reach: a chasm full of lava.
    for (int d = 0; d < 48; d++)
      for (int side = -1; side <= 1; side += 2) {
        int at = *x + side * d, row = top - up + g_ow.window_y0;
        if (at < g_ow.window_x0 || at >= g_ow.window_x0 + kOwWindowW || !SatchelLands(at, &row)) continue;
        *x = at, *y = row;
        return;
      }
}

void OwGive(int p, uint8_t item, int n) {
  while (n && OwInvAdd(&g_ow.inv[p], item)) n--;
  if (!n || g_ow.arena || g_ow.satchels.used == kSatchelMax) return;  // Nobody's satchel makes way for this.
  int x = g_ow.window_x0 + OwTileOf(*(int16 *)SmwPlayerCtxByte(p, &player_xpos) + 8);
  int y = g_ow.window_y0 + OwTileOf(*(int16 *)SmwPlayerCtxByte(p, &player_ypos) + 24);
  OwInv rest = {.item = {item}, .count = {n}};
  SettleSatchel(&x, &y);
  OwDrop(&g_ow.satchels, &rest, OwZonePlayer(p), x, y, g_ow.clock, true);
}

void OwRespawn(void) {
  if (Arriving()) {
    player_yspeed = 0;
    return;
  }
  int p = SmwPlayerCtxLoaded();
  if (g_ow.arena && OwArenaFell(p))
    return;
  if (player_riding_yoshi_flag && sprites_yoshi_slot_index)  // Killed without a hit. His Yoshi stays where he died.
    spr_table00c2[sprites_yoshi_slot_index - 1] = 0;
  player_riding_yoshi_flag = 0;
  if (g_ow_zones) OwZoneChangeLives(p, -1);
  OwMineCancel(p);
  int player = OwZonePlayer(p);
  g_ow.acts[p].bed_question = 0;
  g_ow.sleeping[player] = 0;  // Ticket 126: death ends the sleep.
  OwActs *a = &g_ow.acts[p];
  a->drop_frames = a->fall_from = 0;  // A death ends the fall.
  int x = g_ow.window_x0 + OwTileOf((int16)player_xpos + 8);
  int y = g_ow.window_y0 + OwTileOf((int16)player_ypos + 24);
  if (a->fort && a->room)
    x = a->entry_x, y = a->entry_y;
  SettleSatchel(&x, &y);
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    if (!OwBossOpenRoom(b) && OwBossFighting(b) && (OwBossAlive(b) & (1 << player))) {
      x = b->arena.gate_in + (b->arena.lantern < b->arena.gate_in ? -1 : 1);
      y = b->arena.floor - 1;
      break;
    }
  }
  ClosePack(p);
  OwInv before = g_ow.inv[p];
  uint32_t loss = OwDeathLoss(&g_ow.satchels, &g_ow.inv[p], player, x, y, g_ow.clock,
                              g_ow.coins[p]);
  g_ow.coins[p] -= loss;
  OwHudLoss(player, loss, &before, &g_ow.inv[p]);
  if (OwHurtLog())
    printf("ow death p%d at %d,%d lost %u coins, %d satchels\n", player, x, y, loss, g_ow.satchels.used), fflush(stdout);
  if (OwBossRespawn(p))
    return;
  // A bed point stores the world floor row. OwTileAt takes a window-relative row.
  if (OwBedOpen(player) &&
      OwTileAt(g_ow.beds.x[player], g_ow.beds.y[player] - 1 - g_ow.window_y0) != kOwBed) {
    g_ow.beds.valid[player] = 0;
    if (OwHurtLog())
      printf("ow respawn p%d: bed at %d,%d is gone\n", player, g_ow.beds.x[player], g_ow.beds.y[player]), fflush(stdout);
  }
  // Ticket 221: a spawn outside the window is gone to as a home is, not to the window's nearest column.
  if (OwFortRespawn(p) || OwHomeOpen(player) || OwBedOpen(player) ||
      g_ow.spawn_x < g_ow.window_x0 + 16 || g_ow.spawn_x >= g_ow.window_x0 + kOwWindowW - 16) {
    g_ow.dialogue.player[player] = (OwTalk){0};
    OwHpFill(&g_ow.hp[p]);
    player_xspeed = player_yspeed = player_current_state = 0;
    timer_player_hurt = 127;
    if (g_ow_zones)
      OwZoneReturnHome(player);
    else
      OwReturnHome(player);
    return;
  }
  int t;
  if (g_ow.spawn_x >= g_ow.window_x0 && g_ow.spawn_x < g_ow.window_x0 + kOwWindowW)
    t = g_ow.spawn_x - g_ow.window_x0;
  else
    t = g_ow.spawn_x < g_ow.window_x0 ? 0 : kOwWindowW - 1;
  while (OwChasmOpen(g_ow.seed, g_ow.window_x0 + t))  // Ticket 241: the window's edge may be over a chasm.
    t += t < kOwWindowW / 2 ? 1 : -1;
  // Ticket 103: when the spawn column's surface is not well inside the window (the player died deep), the window moves
  // to the surface at the next frame start (OwRebaseStep); this player then stands on it.
  int surf = OwSurface2(g_ow.seed, g_ow.window_x0 + t);
  if (surf - (int)g_ow.window_y0 < 3 || surf - (int)g_ow.window_y0 > kOwWindowH - 5) {
    int y0 = OwStartY0(g_ow.seed, g_ow.window_x0 + t);
    g_ow.respawn_who = (uint8_t)(p + 1), g_ow.respawn_y0 = (uint16_t)y0, g_ow.respawn_ypos = (uint16_t)((surf - y0) * 16 - 32);
    player_xpos = t * 16;
    OwHpFill(&g_ow.hp[p]);
    player_xspeed = player_yspeed = 0;
    player_current_state = 0;
    timer_player_hurt = 127;
    if (OwHurtLog())
      printf("ow respawn p%d to the surface: window y0 %d -> %d\n", p, g_ow.window_y0, y0), fflush(stdout);
    return;
  }
  int col = -1, row = 0;
  for (int d = 0; d < kOwWindowW && col < 0; d++) {
    for (int s = 0; s < 2 && col < 0; s++) {
      int c = s ? t - d : t + d;
      if (c < 0 || c >= kOwWindowW || OwChasmOpen(g_ow.seed, g_ow.window_x0 + c))
        continue;
      for (int y = 0; y < kOwWindowH; y++) {
        if (!OwPassable(OwTileAt(g_ow.window_x0 + c, y))) {
          col = c, row = y;
          break;
        }
      }
    }
  }
  if (col < 0) {  // No solid tile in the whole window (only possible if dug away): the generated surface.
    col = t;
    row = OwSurface2(g_ow.seed, g_ow.window_x0 + t) - g_ow.window_y0;
    row = row < 0 ? 0 : row >= kOwWindowH ? kOwWindowH - 1 : row;
  }
  player_xpos = col * 16;
  player_ypos = row * 16 - 32;  // Same as OwSpawnPlayer: small Mario's ypos is 32 above his feet.
  OwHpFill(&g_ow.hp[p]);
  player_xspeed = player_yspeed = 0;
  player_current_state = 0;
  timer_player_hurt = 127;
  if (OwHurtLog())
    printf("ow respawn p%d x=%d y=%d\n", p, player_xpos, player_ypos), fflush(stdout);
}

// SMW_OW_HURT_EVERY=N (debug): every N frames, take a hit for player 0 as an enemy hit
// would, to exercise the ticket 026 path. Driven by snes_frame_counter, which the rollback
// snapshot saves and restores, so the self-check replay sees the same hits. Only in-level
// (mode 20), once the boot has run.
static void OwHurtDebugTick(void) {
  static int every = -1;
  if (every < 0) {
    const char *s = getenv("SMW_OW_HURT_EVERY");
    every = s ? atoi(s) : 0;
  }
  if (every <= 0 || !g_ow.booted || misc_game_mode != 20)
    return;
  if (snes_frame_counter % every)
    return;
  DamagePlayer_Hurt();  // The stock hit path; its guard skips hits during the flash.
}

// Ticket 127: once a new day has begun, the coin blocks hit on an earlier day go back to being
// coin blocks. The hits await in g_ow.refill (snapshot and hash). The restore writes through the
// same paths as player edits - OwSetTile inside the window, the edit store outside - so zones,
// saves and rollback see them. A block dug up or replaced in the meantime is gone for good.
static void OwRefillStep(void) {
  uint32_t day = g_ow.clock / kOwDayFrames;
  if (day == g_ow.refill.day || misc_game_mode != 20)
    return;
  OwRefillEntry due[kOwRefillN];
  uint32_t n = OwRefillDue(&g_ow.refill, day, due, kOwRefillN);
  for (uint32_t i = 0; i < n; i++) {
    int x = due[i].x, y = due[i].y, wx = x - g_ow.window_x0, wy = y - g_ow.window_y0;
    if (OwTileAt(x, wy) != kOwUsedBlock)
      continue;  // Dug up or replaced: gone for good.
    if ((unsigned)wx < kOwWindowW && (unsigned)wy < kOwWindowH)
      OwSetTile(wx, wy, OwTileToMap16(kOwCoinBlock));  // Journalled through OwZonesNoteEdit.
    else
      OwStoreSet(&g_ow.edits, x, y, kOwNoEdit);  // The entry was a generated coin block: back to generation.
    if (OwHurtLog())
      printf("ow refill: coin block back at %d,%d on day %u (hit day %u) frame %d\n", x, y, day, due[i].day, snes_frame_counter), fflush(stdout);
  }
}

// Ticket 089d, SCRIPT 9: whoever lives in the first village stands around the players the ending has brought home, for as long as there is
// something to say, and then walks back to where the day has them.
static void Homecoming(OwTown *town) {
  uint32_t last = 0;
  for (int p = 0; p < kOwPlayers; p++)
    if (g_ow.story.home_at[p] > last) last = g_ow.story.home_at[p];
  uint32_t t = g_ow.clock + 1 - last;
  if (!last || t > 7200 || !town->count || town->left != OwVillageAt(g_ow.seed, OwNearestVillageStart(g_ow.seed, 16)).left) return;
  int back = t > kEndPage * kEndPages ? (t - kEndPage * kEndPages) / 2 : 0, mid = (town->right - town->left) / 2 * 16;
  static const int8_t kPlace[5] = {-52, 48, -28, 26, 72};
  for (int i = 0; i < town->count; i++) {
    OwNpc *a = &town->actors[i];
    int to = mid + kPlace[i], far = a->x - to;
    if (a->state > kNpcInside || (back && abs(far) <= back)) continue;  // In danger, dead, or home.
    a->state = back ? kNpcWalk : kNpcIdle, a->facing_left = back ? far < 0 : to > mid;
    a->x = to + (far < 0 ? -back : back);
  }
}

// Ticket 145: the pointer is an offset from where each player stood when their machine drew the last frame, so it is
// made a world tile here, before the window or anyone moves.
void OwAimLatch(void) {
  for (int p = 0; p < kOwPlayers; p++) {
    const OwPad *in = RtlOwPad(p);
    OwActs *a = &g_ow.acts[p];
    int cx, cy;
    a->aimed = !(in->act & kOwActAim) || g_ow.map.cursor[OwZonePlayer(p)].open ? kOwAimFront : in->half_hi & kOwPadStepped ? kOwAimStepped : kOwAimPointer;
    OwAimAnchor((int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos), (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos), &cx, &cy);
    a->wx = a->aimed == kOwAimPointer ? g_ow.window_x0 + cx + in->ax : a->aimed ? in->ax : 0;
    a->wy = a->aimed == kOwAimPointer ? g_ow.window_y0 + cy + in->ay : a->aimed ? in->ay : 0;
  }
}

// Called every frame from InitAndMainLoop_ProcessGameMode while g_ow.active. The first
// frame runs OwBoot (which leaves misc_game_mode at 18); later frames return at once, so
// the stock mode dispatch runs the level load unchanged.
void OwBootStep(void) {
  if (!g_ow.booted)
    OwBoot();
  g_ow.clock++;  // Day/night clock (ticket 049): one step per simulated frame. Rollback replays
                 // the same frames through the same hook, and the clock is in the snapshot, so
                 // a replay advances it identically.
  // SMW_OW_CLOCK_JUMP=frame:value,... (debug, ticket 127): on the frame whose counter is `frame`, add
  // `value` frames to the clock, to cross a dawn without waiting it out. The same frame counter
  // fires the same way in a rollback replay, so the jump is part of the simulated frame.
  static int jumps = -1;
  static long jump[16][2];
  if (jumps < 0) {
    jumps = 0;
    const char *s = getenv("SMW_OW_CLOCK_JUMP");
    for (int n; s && jumps < 16 && sscanf(s, "%ld:%ld%n", &jump[jumps][0], &jump[jumps][1], &n) == 2 && jump[jumps][1] > 0; jumps++)
      s += n + (s[n] == ',');
  }
  for (int i = 0; i < jumps; i++)
    if (snes_frame_counter == (int)jump[i][0])
      g_ow.clock += (uint32_t)jump[i][1];
  if (OwPrimaryZone()) OwExpire(&g_ow.satchels, g_ow.clock, g_ow.satchels.difficulty == kDeathHard ? 1 : 2);
  if (g_ow.arena) OwArenaStep();
  OwRefillStep();
  OwShiftTestStep();
  // SMW_OW_RISE=n (debug, ticket 103): player 0 floats up n px a frame (use SMW_OW_CAMY=100,124,3,5,1 so the camera follows him in the air), to climb back
  // up a dug shaft without placing blocks. Part of the simulated frame, so rollback and the self-check replay it. Online both machines must set it the same.
  static int rise = -1;
  if (rise < 0)
    rise = getenv("SMW_OW_RISE") ? atoi(getenv("SMW_OW_RISE")) : 0;
  if (rise && misc_game_mode == 20) {
    player_ypos -= rise;
    player_yspeed = 0;
  }
  if (misc_game_mode == 20) {
    OwAimLatch();
    double shift = OwProfileTime();
    if (!g_ow.arena) OwRebaseStep();
    if (g_ow_stats.enabled) g_ow_stats.rebase += OwProfileTime() - shift;
    if (g_ow.clock == 120 && getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 21) {
      int x, y;
      OwAimTarget(player_xpos, player_ypos, player_facing_direction & 1, 0, 0, false, &x, &y);
      OwSetTile(x, y + 1, OwTileToMap16(kOwStone));
    }
    OwFortStep();
    for (int p = 0; p < OwZoneSlots(); p++)
      OwMealTick(&g_ow.farm.meals[OwZonePlayer(p)], &g_ow.hp[p]);
    OwStepBombs();
    if (g_ow.clock == 390 && getenv("SMW_OW_SCRIPT") && atoi(getenv("SMW_OW_SCRIPT")) == 21 && OwFlushWindow())
      OwLoadWindow(g_ow.window_x0);
    OwWorkStep();
    OwFlowFrame();
    if (!g_ow.arena) {
      OwTownStep();
      OwNpcStep(&g_ow.town, &g_ow.folks, &g_ow.towns, g_ow.seed, g_ow.window_x0, g_ow.window_y0,
                g_ow.window_x0 + OwTileOf((int16)*(uint16 *)SmwPlayerCtxByte(0, &player_xpos)), g_ow.clock, &g_ow.jobs, &g_ow.settle);
      Homecoming(&g_ow.town);
      OwFolkFollowSlopes();
    }
    if ((g_ow.clock == kRaidDusk || g_ow.clock == kRaidDusk + 20) && getenv("SMW_OW_SCRIPT")) {
      int script = atoi(getenv("SMW_OW_SCRIPT"));
      if (script >= 244 && script <= 246 && g_ow.town.count) {
        if (g_ow.clock == kRaidDusk)
          OwSpawnEnemy(kOwSprGoomba, player_xpos + 80, (g_ow.town.floor - g_ow.window_y0 - 1) * 16);
        else if (script != 244)  // Shops normally shut during a raid.
          g_ow.dialogue.player[0] = (OwTalk){g_ow.town.actors[0].who, script == 245 ? kOwNightLine : kOwBuy};
      }
    }
    double actors = OwProfileTime();
    OwRaidStep();
    OwBossGameStep();
    OwHauntStep();
    OwFolkStep();
    OwVoiceStep();  // Ticket 212: the blips of the talks, after the talk logic.
    OwDoorStep();
    OwYoshiStep();
    if (!g_ow.arena) OwSpawnGameStep();  // Open-world enemy spawning (ticket 050); after the window rebase, once every 8 frames.
    OwEnemyHpStep();    // Enemy HP per slot (ticket 053): set when a slot becomes alive, cleared when it goes to 0.
    if (g_ow_stats.enabled) g_ow_stats.spawn += OwProfileTime() - actors;
  }
}

// The game gets no input this frame, and buttons held now do nothing until they are pressed again.
static void OwTakeInput(int p) {
  OwActs *a = &g_ow.acts[p];
  a->drop_frames = 0;
  a->used |= a->held;
  a->held = a->press = 0;
  io_controller_hold1 = io_controller_hold2 = io_controller_press1 = io_controller_press2 = 0;
}

// A well occupies the two air cells above its foundation. Check the live table
// too: offline edits may not have reached the store yet.
bool OwWellClear(int x) {
  int y = OwSurface2(g_ow.seed, x);
  if (!OwWellUnbuilt(&g_ow.edits, x, y) || OwPlotAt(&g_ow.farm, x, y)) return false;
  for (int j = 0; j <= 2; j++) {
    int row = y - j - g_ow.window_y0;
    if ((unsigned)(x - g_ow.window_x0) < kOwWindowW && (unsigned)row < kOwWindowH &&
        OwTileAt(x, row) != OwGenTile(g_ow.seed, x, y - j)) return false;
  }
  return true;
}

static bool Wind(void) { return (g_ow.story.beaten & OwStoryBit(4)) != 0; }

bool OwWellHere(int x) {
  return ((Wind() && OwVillageWell(g_ow.seed, x) == x) ||
          OwWellInRegion(g_ow.seed, OwSurfaceRegion(g_ow.seed, x)) == x) && OwWellClear(x);
}

// Wilderness wells in discovery order, then villages outward from the source.
// Stop at the requested page, so unlocking Wind never enumerates the world.
int OwWellList(int origin, int start, int *out, int capacity) {
  int n = 0;
  for (unsigned i = 0; i < g_ow.wells.count; i++) {
    int x = g_ow.wells.x[i];
    if (x != origin && OwWellClear(x) && start-- <= 0) {
      out[n++] = x;
      if (n == capacity) return n;
    }
  }
  if (!Wind()) return n;
  int band = origin / 600;
  // Village centres are 600 columns apart, at offset 300.
  enum { bands = ((kOwGen2MaxCx + 1) * kOwChunk + 300) / 600 };
  int limit = g_ow.rules >= kOwBounded ? OwWorldWidth(OwWorldRules()) / 600 : bands + abs(band);
  for (int d = 0; d <= limit; d++) {
    for (int sign = 1; sign >= -1; sign -= 2) {
      if (!d && sign < 0) continue;
      int b = band + sign * d;
      if (b < -bands || b >= bands) continue;
      int x = OwVillageWell(g_ow.seed, b * 600 + 300);
      if (x != kWellNone && x != origin && OwWellClear(x) && start-- <= 0) {
        out[n++] = x;
        if (n == capacity) return n;
      }
    }
  }
  return n;
}

static void WellTravel(int player, int x) {
  g_ow.well_menu[player] = (OwWellMenu){.pending = 1, .target = x};
  player_xspeed = player_yspeed = 0;
  if (g_ow_zones) OwZoneReturnHome(player);
  else OwReturnHome(player);
}

bool OwPipeOpen(const OwPipe *at, int rows) {
  for (int i = 0; i < 2 * rows; i++) {
    int x = at->x + (i & 1), y = at->y - 1 - i / 2, row = y - g_ow.window_y0;
    int t = (unsigned)(x - g_ow.window_x0) < kOwWindowW && (unsigned)row < kOwWindowH ? OwTileAt(x, row) :
            OwWorldTile(&g_ow.edits, g_ow.seed, x, y);  // The store can lag behind the live table, as for a well.
    if (!OwPassable(t) || t == kOwLava || t == kMatSpikes) return false;
  }
  return true;
}

int OwPipeNth(const OwWellMenu *m, int n) {
  for (int i = 0; i < (int)g_ow.wells.pipes && n >= 0; i++)
    if ((g_ow.wells.pipe[i].x != m->origin || g_ow.wells.pipe[i].y != m->origin_y) && n-- == 0) return i;
  return -1;
}

static bool PipeTravel(int player, int i) {
  const OwPipe *to = &g_ow.wells.pipe[i];
  if (!OwPipeOpen(to, player_riding_yoshi_flag ? 3 : 2)) {
    io_sound_ch3 = 42;
    return false;
  }
  if (getenv("SMW_OW_LOG"))
    printf("pipe travel p%d %d,%d -> %d,%d\n", player, g_ow.well_menu[player].origin, g_ow.well_menu[player].origin_y, to->x, to->y), fflush(stdout);
  g_ow.well_menu[player] = (OwWellMenu){.pending = 1, .pipe = 1, .target = to->x, .target_y = to->y};
  player_xspeed = player_yspeed = 0;
  io_sound_ch1 = 4;
  if (g_ow_zones) OwZoneReturnHome(player);
  else OwReturnHome(player);
  return true;
}

// Down on a travel pipe, or use beside it: to the only other one at once, else a list.
static bool PipeInput(int p, int player, bool use, int pipe, bool down, int press, int cell, bool confirm, bool back) {
  OwWellMenu *m = &g_ow.well_menu[player];
  bool open = m->open && m->pipe == 1;
  if (!open && (m->open || (!use && !down))) return false;
  if (player_current_state || misc_game_mode != 20 || g_ow.arena || player_carrying_something_flag1) {
    if (open) *m = (OwWellMenu){0};
    return false;
  }
  int x = g_ow.window_x0 * 16 + (int16)player_xpos + 8;
  int feet = g_ow.window_y0 * 16 + (int16)player_ypos + (player_riding_yoshi_flag ? 48 : 32);
  if (!open) {
    int at = pipe;
    for (int i = 0; i < (int)g_ow.wells.pipes && at < 0; i++) {
      int dx = x - g_ow.wells.pipe[i].x * 16 - 16, dy = feet - g_ow.wells.pipe[i].y * 16;
      if (abs(dx) < 20 && abs(dy) <= 2 && !player_in_air_flag) at = i;
      else if (use && abs(dx) < 36 && dy > 0 && dy <= 32) at = i;
    }
    if (at < 0) return false;
    if (OwWellBlocked(g_ow.bosses, &g_ow.raids, g_ow.clock)) {
      io_sound_ch3 = 42;
      return true;
    }
    *m = (OwWellMenu){.open = 1, .pipe = 1, .origin = g_ow.wells.pipe[at].x, .origin_y = g_ow.wells.pipe[at].y};
    if (g_ow.wells.pipes == 2) PipeTravel(player, OwPipeNth(m, 0));  // If its other end is blocked, the list says so.
    return true;
  }
  if (back || OwWellBlocked(g_ow.bosses, &g_ow.raids, g_ow.clock) || OwPipeAt(&g_ow.wells, m->origin, m->origin_y) < 0 ||
      abs(x - m->origin * 16 - 16) > 40 || abs(feet - m->origin_y * 16 - 16) > 40) {
    *m = (OwWellMenu){0};
    return true;
  }
  int index = m->cursor + (cell ? cell - kWellClick : (press >> 2 & 1) - (press >> 3 & 1));
  if (OwPipeNth(m, index) >= 0) m->cursor = index;
  else while (m->cursor && OwPipeNth(m, m->cursor) < 0) m->cursor--;  // Someone took one away.
  if (confirm && OwPipeNth(m, m->cursor) >= 0) PipeTravel(player, OwPipeNth(m, m->cursor));
  return true;
}

// The villager under the pointer or beside this slot, shared with the HUD.
const OwNpc *OwVillagerAt(int p, int ahead) {
  int dir = *SmwPlayerCtxByte(p, &player_facing_direction) & 1;
  int x = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_xpos) + 8 + (dir ? ahead : -ahead);
  int feet = (int16)*(uint16 *)SmwPlayerCtxByte(p, &player_ypos) + (*SmwPlayerCtxByte(p, &player_riding_yoshi_flag) ? 48 : 32);
  int tx, ty;
  if (g_ow.acts[p].aimed == kOwAimPointer) {
    if (!OwPlayerTarget(p, &tx, &ty)) return NULL;
    int wx = g_ow.window_x0 + tx, wy = g_ow.window_y0 + ty;
    // Pointer interactions require the selector to cover the villager's tile.
    // The proximity helper below is retained for keyboard and controller play.
    for (int i = 0; i < g_ow.town.count; i++) {
      const OwNpc *npc = &g_ow.town.actors[i];
      if (npc->state == kNpcGone || npc->floor != wy + 1) continue;
      int nx = g_ow.town.left + OwTileOf(npc->x + 8);
      if (wx == nx) return npc;
    }
    return NULL;
  }
  return OwNpcTalkTarget(&g_ow.town, g_ow.window_x0, g_ow.window_y0, x, feet);
}

// A town's banner, used: which houses it knows and what they lack. Up and down go through the list.
static bool BannerInput(int p, int player, bool use, int press, bool back) {
  OwWellMenu *m = &g_ow.well_menu[player];
  bool open = m->open && m->pipe == 3;
  if (!open && (m->open || !use || (g_ow.acts[p].aimed != kOwAimStepped && OwVillagerAt(p, 0)))) return false;  // Someone beside it is who they mean.
  int x = g_ow.window_x0 * 16 + (int16)player_xpos + 8;
  int feet = g_ow.window_y0 * 16 + (int16)player_ypos + (player_riding_yoshi_flag ? 48 : 32);
  int i = OwTownAt(&g_ow.towns, OwTileOf(x));
  const OwTownSite *site = i < 0 ? NULL : &g_ow.towns.site[i];
  if (!site || player_current_state || misc_game_mode != 20 || g_ow.arena || player_carrying_something_flag1 ||
      abs(x - site->x * 16 - 8) > 40 || abs(feet - site->y * 16 - 16) > 20) {
    if (open) *m = (OwWellMenu){0};
    return false;
  }
  if (!open) {
    *m = (OwWellMenu){.open = 1, .pipe = 3, .origin = site->x, .origin_y = site->y};
  } else if (back) {
    *m = (OwWellMenu){0};
  } else {
    int to = m->cursor + (press >> 2 & 1) - (press >> 3 & 1);
    m->cursor = IntMax(0, IntMin(to, kTownHomes + kTownBeds - 1));
  }
  return true;
}

static bool WellInput(int p, int player, bool use, const OwUse *chosen, int press, int cell, bool confirm, bool back) {
  OwWellMenu *m = &g_ow.well_menu[player];
  int col = g_ow.window_x0 + (((int16)player_xpos + 8) >> 4);
  int feet = g_ow.window_y0 * 16 + (int16)player_ypos + 32;
  // Script 168 skips the long hike to the second sleeping well. Both
  // awakenings and both return trips use the normal controls.
  static int script = -1;
  if (script < 0) script = getenv("SMW_OW_SCRIPT") ? atoi(getenv("SMW_OW_SCRIPT")) : 0;
  if (script == 168 || script == 174) {  // 174: on a Yoshi.
    if (g_ow.clock % 100 == 0)
      printf("well f%u p%d column %d awake %u\n", g_ow.clock, player, col, g_ow.wells.count), fflush(stdout);
    if (!player && g_ow.clock == (script == 174 ? 600 : 220)) {
      for (int r = 2; r < 100; r++) {
        int x = OwWellInRegion(g_ow.seed, r);
        if (x != kWellNone) {
          WellTravel(player, x);
          return true;
        }
      }
    }
  }
  if (!m->open && !use) return false;
  if (player_current_state || misc_game_mode != 20 || g_ow.arena || player_carrying_something_flag1) {
    *m = (OwWellMenu){0};
    return false;
  }
  if (!m->open) {
    for (int i = 0; i < 3; i++) {
      int x = col + (i == 2 ? -1 : i), y = OwSurface2(g_ow.seed, x);
      if (chosen && x != chosen->x) continue;
      if (abs(feet - y * 16) > 16 || !OwWellHere(x)) continue;
      if (OwVillageWell(g_ow.seed, x) != x && !OwWellAwake(&g_ow.wells, x)) {
        if (OwWellWake(&g_ow.wells, x)) io_sound_ch1 = 4;
      } else if (!OwWellBlocked(g_ow.bosses, &g_ow.raids, g_ow.clock)) {
        *m = (OwWellMenu){.open = 1, .origin = x};
      }
      return true;
    }
    return false;
  }
  if (back || OwWellBlocked(g_ow.bosses, &g_ow.raids, g_ow.clock) || abs(col - m->origin) > 1 ||
      abs(feet - OwSurface2(g_ow.seed, m->origin) * 16) > 16 || !OwWellHere(m->origin)) {
    *m = (OwWellMenu){0};
    return true;
  }
  int dy = (press >> 2 & 1) - (press >> 3 & 1);
  // Mouse cells are offsets from the selection (the list can exceed 255).
  if (cell) dy = cell - kWellClick;
  if (!dy && !confirm) return true;
  int index = m->cursor + dy, target;
  if (index < 0 || !OwWellList(m->origin, index, &target, 1)) return true;
  m->cursor = index;
  if (confirm && OwWellHere(target)) {
    if (getenv("SMW_OW_LOG"))
      printf("well travel p%d %d -> %d\n", player, m->origin, target), fflush(stdout);
    WellTravel(player, target);
  }
  return true;
}

static bool BedAvailable(int player, int x, int y) {
  return !OwHauntAt(&g_ow.towns.haunts, x, y, 0) &&
         !(g_ow.town.count && OwHostile(&g_ow.folks, player, g_ow.town.left));
}

static OwUse FurnitureAt(int player, int x, int y) {
  int tile = OwTileAt(x, y - g_ow.window_y0), station = OwStationIndex(tile);
  if (tile == kMatSign) {
    OwLandmark a = OwLandmarkAt(g_ow.seed, x, y, tile);
    if (a.kind) return (OwUse){kUseLandmark, x, y, 1, 1, a.kind};
  }
  if (station) return (OwUse){kUseStation, x, y, 1, 1, station};
  if (tile == kOwBed && BedAvailable(player, x, y)) return (OwUse){kUseBed, x, y, 1, 1};
  if (tile == kOwChest && OwChestAccess(&g_ow.claims, player, g_ow.seed, x, y))
    return (OwUse){kUseChest, x, y, 1, 1};
  return (OwUse){0};
}

// Both the mouse and the controller selector target furniture directly.
// Both the HUD and a new use press ask here. Read the requested slot even
// when another player's context is loaded for drawing.
OwUse OwUseTarget(int slot) {
  int player = OwZonePlayer(slot), x0 = g_ow.window_x0, y0 = g_ow.window_y0;
  const OwActs *a = &g_ow.acts[slot];
  const OwInv *v = &g_ow.inv[slot];
  if (misc_game_mode != 20 || *SmwPlayerCtxByte(slot, &player_current_state) || g_ow.arena ||
      v->open || v->quiet || g_ow.map.cursor[player].open || g_ow.dialogue.player[player].line ||
      g_ow.sleeping[player] || a->bed_question || g_ow.chests.menu[player].index || g_ow.well_menu[player].open)
    return (OwUse){0};
  OwSearch q = {0};
  if (!OwPlayerTarget(slot, &q.tx, &q.ty)) return q.best;
  q.pointer = a->aimed == kOwAimPointer;
  q.right = *SmwPlayerCtxByte(slot, &player_facing_direction) & 1;
  q.x = x0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos) + 8;
  q.feet = y0 * 16 + (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos) + 32;
  int col = OwTileOf(q.x), row = OwTileOf(q.feet);
  q.tx += x0, q.ty += y0;
  // The selector already accounts for line of sight. Resolve furniture
  // before considering any proximity shortcuts or nearby actors.
  if (a->aimed && OwInReach(q.tx - col, q.ty - OwTileOf(q.feet - 8))) {
    OwUse selected = FurnitureAt(player, q.tx, q.ty);
    if (selected.kind) return selected;
  }
  if (q.pointer && OwWallFits(slot, q.tx - x0, q.ty - y0)) return q.best;
  int item = OwInvSelectedItem(v);
  if (item == kOwItemBlueprint) return (OwUse){kUsePlan, q.tx, q.ty, 1, 1};
  for (int x = col - 1; x <= col + 1; x++) {
    if (!a->aimed) {
      for (int y = row - 2; y <= row; y++) {
        OwUse nearby = FurnitureAt(player, x, y);
        if (nearby.kind && (nearby.kind == kUseStation || y >= row - 1)) OwConsider(&q, nearby);
      }
    }
    int floor = OwSurface2(g_ow.seed, x);
    if (!*SmwPlayerCtxByte(slot, &player_carrying_something_flag1) && abs(q.feet - floor * 16) <= 16 && OwWellHere(x))
      OwConsider(&q, (OwUse){kUseWell, x, floor - 2, 1, 2});
  }
  // Keep the existing selector reach for doors as well as the three adjacent columns.
  for (int i = -1; i <= 2; i++) {
    int x = i == 2 ? q.tx : col + i, y = i == 2 ? q.ty : OwTileOf(q.feet - 8);
    if (!OwDoor(OwTileAt(x, y - y0))) continue;
    int top = y;
    while (OwDoor(OwTileAt(x, top - y0 - 1))) top--;
    while (OwDoor(OwTileAt(x, y - y0 + 1))) y++;
    OwConsider(&q, (OwUse){kUseDoor, x, top, 1, y - top + 1});
  }
  if (*SmwPlayerCtxByte(slot, &player_riding_yoshi_flag)) q.feet += 16;
  if (!*SmwPlayerCtxByte(slot, &player_carrying_something_flag1)) {
    int town = OwTownAt(&g_ow.towns, col);
    if (town >= 0) {
      const OwTownSite *site = &g_ow.towns.site[town];
      if (abs(q.x - site->x * 16 - 8) <= 40 && abs(q.feet - site->y * 16 - 16) <= 20)
        OwConsider(&q, (OwUse){kUseBanner, site->x, site->y, 1, 1});
    }
    for (unsigned i = 0; i < g_ow.wells.pipes; i++) {
      OwPipe pipe = g_ow.wells.pipe[i];
      int dx = abs(q.x - pipe.x * 16 - 16), dy = q.feet - pipe.y * 16;
      if ((dx < 20 && abs(dy) <= 2 && !*SmwPlayerCtxByte(slot, &player_in_air_flag)) || (dx < 36 && dy > 0 && dy <= 32))
        OwConsider(&q, (OwUse){kUsePipe, pipe.x, pipe.y, 2, 2, i});
    }
  }
  if (!OwItemIsBlock(item))
    for (int i = 0; i < kYoshiMax; i++) {
      const OwYoshi *b = &g_ow.yoshis.rec[i];
      if ((b->stage != kYoshiBaby && b->stage != kYoshiGrown) || b->place == kYoshiRidden) continue;
      int dx = abs(b->x - (q.pointer ? q.tx * 16 + 8 : q.x)), dy = b->y - (q.pointer ? q.ty * 16 + 16 : q.feet);
      if (q.pointer ? dx > 14 || dy < -8 || dy > (b->stage == kYoshiGrown ? 20 : 8) : dx > 24 || abs(dy) > 20) continue;
      int h = b->stage == kYoshiGrown ? 2 : 1;
      OwConsider(&q, (OwUse){kUseYoshi, OwTileOf(b->x), OwTileOf(b->y - 1) + 1 - h, 1, h, i});
    }
  for (int x = q.pointer ? q.tx : col - 1; x <= (q.pointer ? q.tx : col + 1); x++) {
    int y = q.pointer ? q.ty : OwTileOf(q.feet - 1);
    if (OwTileAt(x, y - y0) == kMatNest) OwConsider(&q, (OwUse){kUseNest, x, y, 1, 1});
  }
  OwFortTargets(slot, &q);
  return q.best;
}

// Keep the exact tile while the menu captures input, even across a window shift.
static bool UseInReach(int slot) {
  const OwActs *a = &g_ow.acts[slot];
  int x, y;
  OwAimAnchor((int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_xpos),
              (int16)*(uint16 *)SmwPlayerCtxByte(slot, &player_ypos), &x, &y);
  return OwInReach(a->use_x - g_ow.window_x0 - x, a->use_y - g_ow.window_y0 - y);
}

int OwActiveStationMask(int slot) {
  const OwActs *a = &g_ow.acts[slot];
  int station = kOwRecipes[g_ow.inv[slot].rcursor].station;
  if (!station || !UseInReach(slot)) return 0;
  return OwStationOf(OwTileAt(a->use_x, a->use_y - g_ow.window_y0)) & (1 << station);
}

static bool ChestInput(int player, int slot, bool open, const OwUse *target, uint8_t press, uint8_t cell, bool confirm, bool back, bool stack) {
  OwChests *s = &g_ow.chests;
  OwChestMenu *m = &s->menu[player];
  if (player_current_state || misc_game_mode != 20) {
    *m = (OwChestMenu){0};
    return false;
  }
  if (!m->index && !open) return false;
  int col = (((int16)player_xpos + 8) >> 4), row = ((int16)player_ypos + 32) >> 4;
  if (!m->index) {
    int x0 = col - 1, x1 = col + 1, y0 = row - 1, y1 = row;
    if (target) {
      x0 = x1 = target->x - g_ow.window_x0, y0 = y1 = target->y - g_ow.window_y0;
    }
    for (int y = y0; y <= y1; y++)
      for (int x = x0; x <= x1; x++) {
        int wx = g_ow.window_x0 + x, wy = g_ow.window_y0 + y;
        if (OwTileAt(wx, y) != kOwChest || !OwChestAccess(&g_ow.claims, player, g_ow.seed, wx, wy))
          continue;
        OwChest *c = OwChestOpenFor(&s->table, g_ow.seed, wx, wy, &g_ow.inv[slot]);
        if (c) m->index = c - s->table.entries + 1, io_sound_ch3 = 12;  // Out of the item box; 11, into it, when it closes.
        else io_sound_ch3 = 42;
        return true;
      }
    return false;
  }
  OwChest *c = &s->table.entries[m->index - 1];
  OwInv *v = &g_ow.inv[slot];
  int y = c->y - g_ow.window_y0;
  if (back || !OwInReach(c->x - g_ow.window_x0 - col, y - (row - 1)) ||
      OwTileAt(c->x, y) != kOwChest || !OwChestAccess(&g_ow.claims, player, g_ow.seed, c->x, c->y)) {
    *m = (OwChestMenu){0};
    v->quiet = 1;
    io_sound_ch3 = 11;
  } else {
    if (stack || (cell == kPackStackSimilar && confirm)) {
      io_sound_ch3 = OwChestStackSimilar(c, v) ? 10 : 42;
      return true;
    }
    if (cell && cell <= kChestSlots + kOwSlots) {
      m->side = cell > kChestSlots;
      m->row = cell - 1 - (m->side ? kChestSlots : 0);
    } else if (cell) confirm = false;  // Clicked on a screen that is gone by now.
    else OwChestNavigate(m, (press & 1) - (press >> 1 & 1), (press >> 2 & 1) - (press >> 3 & 1));
    if (confirm) OwChestMove(c, v, &g_ow.coins[slot], m->side, m->row);
  }
  return true;
}

// Use the simulated camera and recorded viewport, never the replay machine's window.
static void MapExplore(int x, int y, const OwPad *in) {
  OwExplored *e = &g_ow.map.explored;
  if (g_ow.arena) return;
  int w = IntMax(128, IntMin(1024, in->half_lo + 256 * (in->half_hi & 127)));
  int h = IntMax(112, IntMin(224, in->half_height));
  int mx = (int16)mirror_current_layer1_xpos + 128;
  int my = (int16)mirror_current_layer1_ypos + 112;
  int left = (g_ow.window_x0 + OwTileOf(mx - w)) >> 5;
  int right = (g_ow.window_x0 + OwTileOf(mx + w - 1)) >> 5;
  if (g_ow.rules >= kOwBounded) {
    left = IntMax(left, OwWorldLeft() >> 5);
    right = IntMin(right, OwWorldRight() >> 5);
  }
  int top = (g_ow.window_y0 + OwTileOf(my - h)) >> 5;
  int bottom = (g_ow.window_y0 + OwTileOf(my + h - 1)) >> 5;
  for (int cx = left; cx <= right; cx++)
    for (int cy = top; cy <= bottom; cy++) OwMapReveal(e, cx, cy);
  if (g_ow.town.count && OwTownOf(&g_ow.towns, g_ow.town.left) < 0 && x >= g_ow.town.left && x <= g_ow.town.right && abs(y - g_ow.town.floor) <= 8) {
    for (unsigned i = 0; i < e->towns; i++)
      if (e->town_x[i] == g_ow.town.left && e->town_y[i] == g_ow.town.floor) return;
    if (e->towns < kMapTowns) {
      e->town_x[e->towns] = g_ow.town.left;
      e->town_y[e->towns++] = g_ow.town.floor;
    }
  }
}

static bool MapInput(int player, const OwPad *in, bool toggle, bool back, bool accept) {
  OwMap *map = &g_ow.map;
  OwMapCursor *m = &map->cursor[player];
  int x = g_ow.window_x0 + OwTileOf((int16)player_xpos + 8);
  int y = g_ow.window_y0 + OwTileOf((int16)player_ypos + 24);
  if (misc_game_mode == 20) MapExplore(x, y, in);
  if (!m->open) {
    if (!toggle) return false;
    *m = (OwMapCursor){x, y, 0, 1};
  } else if (toggle || back) {
    *m = (OwMapCursor){0};
  } else {
    if (in->slot) m->drag_x = m->drag_y = 0;
    m->zoom = IntMax(0, IntMin(2, m->zoom + (in->slot == 1) - (in->slot == 2)));
    int dir = io_controller_hold1;
    int dx = !!(dir & 1) - !!(dir & 2), dy = !!(dir & 4) - !!(dir & 8);
    if (in->act & kOwActAim) {
      int scale = 1 << m->zoom;
      int sx = m->drag_x + in->ax, sy = m->drag_y + in->ay;
      dx += sx / scale, dy += sy / scale;
      m->drag_x = sx % scale, m->drag_y = sy % scale;
    }
    m->x = g_ow.rules >= kOwBounded ? IntMax(OwWorldLeft(), IntMin(OwWorldRight(), m->x + dx)) :
                                     IntMax(-134217728, IntMin(134217727, m->x + dx));
    m->y = IntMax(0, IntMin(511, m->y + dy));
    if (accept) {
      OwExplored *e = &map->explored;
      bool clear = e->pin_x[player] == m->x && e->pin_y[player] == m->y + 1;
      e->pin_x[player] = clear ? 0 : m->x;
      e->pin_y[player] = clear ? 0 : m->y + 1;
    }
  }
  return true;
}

// The chest with the world's first egg has not been opened or dug up.
static bool EggWaits(void) {
  int x, y;
  if (!OwEggChest(g_ow.seed, &x, &y) || OwWorldTile(&g_ow.edits, g_ow.seed, x, y) != kMatChest) return false;
  for (uint32_t i = 0; i < g_ow.chests.table.used; i++)
    if (g_ow.chests.table.entries[i].x == x && g_ow.chests.table.entries[i].y == y) return false;
  return true;
}

static void PackInput(int p, const OwPad *in, int press, bool confirm, bool spin, bool use) {
  OwInv *v = &g_ow.inv[p];
  OwActs *a = &g_ow.acts[p];
  OwPack *pack = &a->pack;
  int cell = in->cell, dx = (press & 1) - (press >> 1 & 1), dy = (press >> 2 & 1) - (press >> 3 & 1);
  confirm |= in->slot == kPackClick;
  use |= in->slot == kPackRight;
  if (spin || cell == kPackCancel || (use && !cell)) {
    if (pack->amount && !spin) OwPackCancel(pack);
    else LeavePack(p);
    return;
  }
  if (v->page) {
    if (cell == kPackInteract) return;
    if (cell && cell <= kOwRecipeCount && !OwPackSelectRecipe(v, cell - 1)) return;
    if (dx) dy = dx * kPackRows;
    if (cell == kPackUp || cell == kPackDown) {
      OwInvRecipeMove(v, cell == kPackUp ? -1 : 1);
      return;
    }
    if (cell == kPackPrev || cell == kPackNext || use) confirm = false;
    if (cell == kPackNext || cell == kPackPrev) dy = cell == kPackNext ? kPackRows : -kPackRows;
    if (dy) OwInvRecipeMove(v, dy);
    if (confirm || cell == kPackMove) {
      int stations = OwActiveStationMask(p);
      bool made = !OwHeartLimit(v, kOwRecipes[v->rcursor].out, OwHpMax(&g_ow.hp[p])) && OwInvCraftPick(v, stations);  // Ticket 218.
      io_sound_ch3 = made ? 10 : 42;
      OwHudCraft(OwZonePlayer(p), made ? v->rcursor : -1);
      if (OwHurtLog()) {
        const OwRecipe *r = &kOwRecipes[v->rcursor];
        printf("ow craft p%d %s %dx%s total %d\n", OwZonePlayer(p), made ? "made" : "refused",
               r->out_count, OwItem(r->out)->name, OwInvCount(v, r->out));
        fflush(stdout);
      }
    }
    return;
  }
  bool target = cell && cell <= kOwSlots + kOwGearCells;
  if (in->slot == kPackRelease) {  // A drag release must never start another pick.
    if (target && pack->amount && !pack->splitting) {
      v->cursor = cell - 1;
      OwPackPick(v, pack);
    } else OwPackCancel(pack);
    return;
  }
  if (pack->splitting) {
    if (dx || dy) cell = dx > 0 || dy < 0 ? kPackMore : kPackLess;
    if (cell == kPackPrev) cell = kPackOne;
    if (cell == kPackNext) cell = kPackHalf;
    if (cell >= kPackLess && cell <= kPackHalf) OwPackSplit(v, pack, cell);
    else if (confirm || cell == kPackMove) OwPackPick(v, pack);
    return;
  }
  if (target) v->cursor = cell - 1;
  OwInvCursor(v, dx, dy);
  if (cell == kPackQuick || (a->press & kOwActDrop)) OwPackQuick(v, pack);
  else if (use || cell == kPackSplit) OwPackSplit(v, pack, cell);
  else if (confirm || cell == kPackMove) OwPackPick(v, pack);
}

// Ticket 213: a long fall hurts. OwActs.fall_from is the world pixel row + 1 where the
// fast fall began, 0 when not falling; acts saves, hashes and moves with its slot.
static void OwFallStep(int p) {
  OwActs *a = &g_ow.acts[p];
  int row = 16 * (int)g_ow.window_y0 + (int16)player_ypos;
  int col = g_ow.window_x0 + (((int16)player_xpos + 8) >> 4);
  int feet = ((int16)player_ypos + 24) >> 4, under = ((int16)player_ypos + 32) >> 4;  // Window rows at and under the feet.
  if (player_current_state || player_swimming_flag || player_climbing_flag || player_riding_yoshi_flag || g_ow.arena ||
      OwLiquid(OwTileAt(col, feet))) {  // A hurt, a swim, a climb, a Yoshi, a boss room, or the water: no fall to judge.
    a->fall_from = 0;
    return;
  }
  if (player_in_air_flag) {
    int speed = (int8)player_yspeed;
    if (speed >= 0x28) {
      if (!a->fall_from)
        a->fall_from = row + 1;
    } else
      a->fall_from = 0;  // A cape glide, a stomp or a bounce ends the fall.
    return;
  }
  if (!a->fall_from)
    return;
  int pixels = row - (a->fall_from - 1);
  a->fall_from = 0;
  int damage = OwFallDamage(pixels);
  if (g_ow.satchels.difficulty == kDeathEasy || OwTileAt(col, under) == kOwCap)
    damage = 0;  // Easy deaths, and a mushroom cap, take the landing.
  else
    for (int i = 0; i < kOwPlayers; i++) {
      const OwCap *cap = &g_ow.caps[i];
      if (cap->until > g_ow.clock && cap->x == col && cap->y - g_ow.window_y0 == under)
        damage = 0;  // Or a bounce cap under the feet.
    }
  if (damage) {
    OwPlayerHurt(damage);
    if (OwHurtLog())
      printf("ow fall p%d %d px damage %d\n", OwZonePlayer(p), pixels, damage), fflush(stdout);
  }
}

static void Breathe(int p) {
  int head = (int16)player_ypos + (player_current_power_up && !player_ducking_flag ? 10 : 20);
  bool under = !player_current_state && !g_ow.arena && !OwWears(&g_ow.inv[p], kOwItemTideCharm) &&
               OwTileAt(g_ow.window_x0 + (((int16)player_xpos + 8) >> 4), head >> 4) == kMatWater;
  if (!OwBreathStep(&g_ow.acts[p].breath, under, OwWears(&g_ow.inv[p], kOwItemReedMask)) || timer_player_hurt) return;
  Hurt(kDrownDamage, true);  // Armor doesn't help.
  if (timer_player_hurt) timer_player_hurt = 30;
}

static void OwInputDamage(int p) {
  g_ow.bombs[p].pending = 0;
  if (OwBlastHitsPlayer())
    OwPlayerHurt(2);
  int blow = OwFolkHitsPlayer(p);
  if (blow)
    OwPlayerHurt(blow);
  OwPvpStep(p);
  // Lava bypasses armor and burns twice a second.
  if (OwTileAt(g_ow.window_x0 + (((int16)player_xpos + 8) >> 4), ((int16)player_ypos + (player_riding_yoshi_flag ? 44 : 28)) >> 4) == kOwLava && !timer_player_hurt && !OwWears(&g_ow.inv[p], kOwItemEmberCloak)) {
    if (!OwYoshiScorch(p)) OwPlayerBurnt(2);
    if (timer_player_hurt)
      timer_player_hurt = 30;
  }
  Breathe(p);
  OwFallStep(p);  // First: the spikes' moment of safety must not take a long fall away.
  if (!player_riding_yoshi_flag && !timer_player_hurt && !g_ow.acts[p].fall_from) {  // Ticket 239: spikes at the body or the feet.
    int col = g_ow.window_x0 + (((int16)player_xpos + 8) >> 4);
    if (OwTileAt(col, ((int16)player_ypos + 20) >> 4) == kMatSpikes || OwTileAt(col, ((int16)player_ypos + 31) >> 4) == kMatSpikes)
      OwPlayerHurt(4);
  }
  if (p == 0)
    OwHurtDebugTick();  // SMW_OW_HURT_EVERY debug hits; see above.
}

// Ticket 268. A bench or a furnace counts when it is a player's own: the village's bench is another block.
static void LessonStep(int p, int player) {
  uint8_t *lesson = &g_ow.lesson[player], was = *lesson;
  if (!was || g_ow.arena || (g_ow.clock & 7)) return;
  OwLessonFacts f = {.morning = g_ow.clock >= kOwDayFrames && !OwIsNight(g_ow.clock), .found = (g_ow.story.found | g_ow.story.beaten) & 1};
  int step = was & kLessonStep, x = (player_xpos + 8) >> 4, y = (player_ypos + 24) >> 4;
  for (int i = 0; step >= kLessonDig && step <= kLessonFurnace && i < 13 * 9; i++) {
    int tile = OwTileAt(g_ow.window_x0 + x - 6 + i % 13, y - 4 + i / 13);
    f.bench |= tile == kMatBench, f.furnace |= tile == kMatFurnace;
  }
  *lesson = OwLessonNext(was, &g_ow.inv[p], f);
  if (*lesson == was) return;
  io_sound_ch3 = 0x29;
  if (getenv("SMW_OW_LOG")) printf("ow lesson f%u p%d %d\n", g_ow.clock, player, *lesson), fflush(stdout);
}

void OwPlayerInput(int p) {
  OwConsoleRun(p);
  // Ticket 145: move and jump are SNES buttons, the rest comes in the player's OwPad.
  OwActs *a = &g_ow.acts[p];
  OwPad record = *RtlOwPad(p);
  const OwPad *in = &record;
  uint16_t *emote = &g_ow.emote[OwZonePlayer(p)];
  *emote = OwEmoteNext(*emote);
  if (record.slot > (kOwPadLook | kOwPadEmote)) {
    *emote = OwEmoteStart(record.slot - (kOwPadLook | kOwPadEmote));
    if (getenv("SMW_OW_LOG")) printf("ow emote p%d %s\n", OwZonePlayer(p), kOwEmoteNames[*emote >> 8]), fflush(stdout);
    record.slot = 0;
  } else if ((unsigned)(record.slot - kOwPadExtra) < kExtras) {
    g_ow.extra[OwZonePlayer(p)] = record.slot - kOwPadExtra;
    record.slot = 0;
  } else if (record.slot & kOwPadLook) {
    uint8_t *look = &g_ow.look[OwZonePlayer(p)];
    if (*look != (record.slot & ~kOwPadLook)) {
      *look = record.slot & ~kOwPadLook;
      if (!p) SmwAlternatingApplyGfx();
    }
    record.slot = 0;
  }
  uint8_t held = in->act & kOwActButtons;
  a->used &= held;
  held &= ~a->used;
  a->press = held & ~a->held;
  a->held = held;
  bool run_press = io_controller_press1 & 0x40;
  io_controller_hold1 |= io_controller_hold2 & 0x40;  // Auto-run adds hold, never press.
  // The game fires, spins the cape and sends out Yoshi's tongue on a new Y; that is the power-up button now.
  io_controller_press1 = (io_controller_press1 & ~0x40) | (a->press & kOwActPower ? 0x40 : 0);
  io_controller_hold2 &= 0x80;  // X, L and R do nothing.
  io_controller_press2 &= 0x80;
  bool solo = OwSoloSession();
  bool reading = misc_game_mode == 20 && OwReading(solo);
  if (!reading) OwInputDamage(p);
  OwInv *v = &g_ow.inv[p];
  if (g_ow.active && !player_current_state)  // The equip slot is the power-up, every frame (ticket 029): hits never take it away.
    player_current_power_up = OwItemPowerUp(v->equip);
  uint8_t was = v->open, press = io_controller_press1;
  // Screens and talks: jump or a click on a row confirms, spin jump or an inventory button closes.
  bool pad = a->aimed == kOwAimStepped;
  bool use = !pad && (a->press & kOwActPlace);
  bool spin = io_controller_press2 & 0x80;  // Spin jump also sets the jump bit.
  bool confirm = ((press & 0x80) && !spin) || (a->press & kOwActBreak && in->cell);
  bool back = spin || (a->press & (kOwActInv | kOwActCraft));
  if (v->quiet && !(io_controller_hold1 & 0x80))
    v->quiet = 0;
  int player = OwZonePlayer(p);
  OwTalk *talk = &g_ow.dialogue.player[player];
  // Remember the actual doorway, including a return trip through the other end.
  const OwFortMan *m = &g_ow.forts.man[player];
  if (m->fort != a->fort || m->room != a->room) {
    a->fort = m->fort, a->room = m->room;
    a->entry_x = g_ow.window_x0 + OwTileOf((int16)player_xpos + 8);
    a->entry_y = g_ow.window_y0 + OwTileOf((int16)player_ypos + 24);
  }
  const char *kill_frame = getenv("SMW_OW_KILL");
  if (kill_frame && player == 0 && misc_game_mode == 20 && snes_frame_counter == strtoul(kill_frame, NULL, 10))
    DamagePlayer_Kill();
  OwMapCursor *map = &g_ow.map.cursor[player];
  bool screen = was || map->open;
  int tx, ty;  // A wall in hand goes behind a bed or a chest before that is used.
  // Ticket 192: A beside someone talks to them; with a controller the place button is only for placing.
  LessonStep(p, player);
  const OwNpc *hail = spin && !screen && !talk->line && !v->quiet && !a->bed_question && !g_ow.sleeping[player] && !g_ow.chests.menu[player].index &&
                      !g_ow.well_menu[player].open && !player_in_air_flag && !player_current_state && misc_game_mode == 20 ? OwVillagerAt(p, 0) : NULL;
  bool wall = use && !screen && !talk->line && !a->bed_question && !g_ow.chests.menu[player].index && !g_ow.well_menu[player].open &&
              OwPlayerTarget(p, &tx, &ty) && OwWallFits(p, tx, ty);
  // A villager standing near a build site must not consume a placement.
  bool building = use && a->aimed == kOwAimPointer && OwItemIsBlock(OwInvSelectedItem(v)) && !(io_controller_hold1 & 4);
  if (wall) use = false;
  int tab = screen && in->cell >= kPackTab && in->cell < kPackTab + 3 ? in->cell - kPackTab : -1;
  if (was && in->slot == kPackRelease && (v->page || in->cell > kOwSlots + kOwGearCells)) {
    OwPackCancel(&a->pack);
    OwTakeInput(p);
    return;
  }
  if (was && !v->page && (spin || (a->press & kOwActInv)) && in->cell && in->cell <= kOwSlots)
    v->cursor = in->cell - 1;
  if (screen && in->cell == kPackClose) {
    LeavePack(p);
    OwTakeInput(p);
    return;
  }
  if (map->open && (tab == 0 || tab == 1 || (back && !spin))) {
    ClosePack(p);
    v->open = 1;
    v->page = tab >= 0 ? tab : !!(a->press & kOwActCraft);
    if (v->page) OwPackStation(v, &a->pack, kStationNone);
    OwTakeInput(p);
    return;
  }
  bool toggle = !a->bed_question && ((a->press & kOwActMap) || (tab == 2 && !map->open)) && !talk->line && !g_ow.chests.menu[player].index &&
                !g_ow.well_menu[player].open && !g_ow.sleeping[player] && misc_game_mode == 20 && !player_current_state;
  if (toggle && was) ClosePack(p);
  if (MapInput(player, in, toggle, spin || use || in->cell == kPackCancel, ((press & 0x80) && !spin) || in->cell == kPackMove)) {
    if (!solo) player_xspeed = player_yspeed = 0;
    OwMineCancel(p);
    OwTakeInput(p);
    return;
  }
  if (!reading && OwBossInput(p)) {
    player_xspeed = player_yspeed = 0;
    OwTakeInput(p);
    return;
  }
  // These controls share the existing cell byte. A receipt click confirms
  // the current row without changing it. Tabs and focus clicks never spend.
  int cell = in->cell;
  if (cell == kPackClose) back = true;
  if (cell == kPackMove || cell == kPackClose) cell = 0;
  bool aimed = a->aimed != kOwAimFront;
  bool interact = !screen && cell == kPackInteract;
  if (interact) cell = 0;
  bool request = interact || (pad ? run_press : use || (!aimed && run_press));
  OwUse target = !hail && request ? OwUseTarget(p) : (OwUse){0};
  if (!aimed && !interact && !(run_press && target.kind == kUseStation) &&
      !(use && target.kind == kUseBed) && !(target.kind == kUseLandmark && (use || (pad && run_press))))
    target = (OwUse){0};
  if (pad || interact) use = target.kind != 0;
  bool rest = false;
  if (a->bed_question || (use && target.kind == kUseBed)) {
    if (!a->bed_question) a->use_x = target.x, a->use_y = target.y;
    int bed_col = a->use_x, bed_row = a->use_y + 1;
    bool available = !player_current_state && misc_game_mode == 20 && UseInReach(p) &&
                     OwTileAt(bed_col, a->use_y - g_ow.window_y0) == kOwBed && BedAvailable(player, bed_col, a->use_y);
    if (available && !a->bed_question) {
      // The spawn choice survives closing the prompt without sleeping.
      g_ow.beds.x[player] = bed_col;
      g_ow.beds.y[player] = bed_row;
      g_ow.beds.valid[player] = 1;
    }
    if (available || a->bed_question) {
      rest = available && a->bed_question && confirm && !back;
      a->bed_question = available && !back && !rest;
      if (back) v->quiet = 1;
      if (!rest) {
        if (!solo) player_xspeed = player_yspeed = 0;
        OwTakeInput(p);
        return;
      }
      use = false;
    }
  }
  bool idle = !screen && !talk->line && !v->quiet && !g_ow.sleeping[player] && !g_ow.chests.menu[player].index && !g_ow.well_menu[player].open &&
              !player_current_state && misc_game_mode == 20 && !g_ow.arena;
  if (use && target.kind == kUseLandmark) {
    int number = OwLandmarkFort(g_ow.seed, target.x, g_ow.story.found);
    if (number) OwStoryFind(number);
    OwHudLandmark(player, target.index, target.x, target.y, number);
    OwMineCancel(p);
    OwTakeInput(p);
    return;
  }
  if (target.kind == kUseStation) {
    OwMineCancel(p);
    OwPackCancel(&a->pack);
    a->use_x = target.x, a->use_y = target.y;
    OwPackStation(v, &a->pack, target.index);
    v->open = v->page = 1;
    OwTakeInput(p);
    return;
  }
  // Without a pointer, Shift keeps its old door shortcut.
  if (idle && run_press && a->aimed == kOwAimFront) OwDoorUse(p);
  if (target.kind == kUseDoor && OwDoorToggle(target.x - g_ow.window_x0, target.y - g_ow.window_y0)) {
    use = false;
    a->used |= kOwActPlace;
    a->held &= ~kOwActPlace, a->press &= ~kOwActPlace;
  }
  bool free = !was && !talk->line && !v->quiet && !g_ow.sleeping[player] && !g_ow.chests.menu[player].index;
  if (OwPlanInput(p, player, use && free && (!aimed || target.kind == kUsePlan), press, cell, confirm, back) || OwJobInput(player, press, cell, confirm, back) ||
      BannerInput(p, player, use && free && (!aimed || target.kind == kUseBanner), press, back) ||
      PipeInput(p, player, use && free && (!aimed || target.kind == kUsePipe), target.kind == kUsePipe ? target.index : -1, (press & 4) && free, press, cell, confirm, back) ||
      WellInput(p, player, use && free && (!aimed || target.kind == kUseWell), aimed ? &target : NULL, press, cell, confirm, back)) {
    if (!solo) player_xspeed = player_yspeed = 0;
    OwMineCancel(p);
    OwTakeInput(p);
    return;
  }
  if (ChestInput(player, p, !was && !talk->line && !v->quiet && !g_ow.sleeping[player] && use && (!aimed || target.kind == kUseChest), aimed ? &target : NULL, press, cell, confirm, back, run_press)) {
    if (!solo) player_xspeed = player_yspeed = 0;
    OwTakeInput(p);
    return;
  }
  if (g_ow.sleeping[player]) {
    if (press || io_controller_press2 || a->press) {
      g_ow.sleeping[player] = 0;  // Woken by a button; that press reaches the game.
    } else {
      player_xspeed = player_yspeed = 0;
      OwTakeInput(p);
      return;
    }
  } else if (rest) {
    g_ow.sleeping[player] = 1;
    // Ticket 276: with zones, SleepStep (ow_zones.c) asks everybody in the world at the end of the round.
    bool all = !g_ow_zones;
    for (int q = 0; q < OwZoneSlots(); q++)
      if (!g_ow.sleeping[OwZonePlayer(q)])
        all = false;
    if (all) {
      g_ow.clock = OwRest(g_ow.clock, g_ow.hp, OwZoneSlots());
      io_sound_ch3 = 0x29;  // Good morning.
      for (int q = 0; q < OwZoneSlots(); q++)
        g_ow.sleeping[OwZonePlayer(q)] = 0;
    }
    player_xspeed = player_yspeed = 0;
    OwTakeInput(p);
    return;
  }
  if (player_current_state || misc_game_mode != 20) {
    if (player_current_state == 9)
      *talk = (OwTalk){0};
  } else if (talk->line || hail || (!was && !v->quiet && use && !building && a->aimed != kOwAimStepped)) {
    bool click = confirm || use;
    if (!talk->line) {
      const OwNpc *npc = hail ? hail : OwVillagerAt(p, 0);
      if (npc)
        OwFolkTalk(p, npc, io_controller_hold1 & 4);
    } else if (!OwTownFind(&g_ow.town, talk->npc)) {
      *talk = (OwTalk){0};  // They died, or the village is out of reach.
    } else if (talk->line == kOwFineLine) {
      if (click || back) {
        uint32_t fine = OwFine(&g_ow.folks, player, g_ow.town.left, __builtin_popcount(g_ow.story.keys[player]));
        talk->line = back ? 0 : g_ow.coins[p] < fine ? kOwPoorLine : kOwPaidLine;
        if (talk->line == kOwPaidLine) {
          g_ow.coins[p] -= fine;
          OwMakePeace(&g_ow.folks, player, g_ow.town.left, g_ow.clock);
          if (OwHurtLog())
            printf("ow fine f%u p%d paid %u, %u left\n", g_ow.clock, player, fine, g_ow.coins[p]), fflush(stdout);
        }
        if (!talk->line) *talk = (OwTalk){0};
        v->quiet = !talk->line;
      }
    } else if (talk->line == kOwLiveLine) {
      if (click || back) {
        if (!back && g_ow.town.count) {
          OwVillage village = OwVillageAt(g_ow.seed, g_ow.town.left);
          int x = g_ow.window_x0 + (((int16)player_xpos + 8) >> 4);
          bool ok = OwClaim(&g_ow.claims, player, &village, x, OwHauntedHomes(&g_ow.towns.haunts, village.left));
          if (getenv("SMW_OW_LOG"))
            printf("ow claim p%d village %d house %d: %s\n", player, village.left,
                   g_ow.claims.house[player] - 1, ok ? "claimed" : "full"), fflush(stdout);
        }
        *talk = (OwTalk){0};
        v->quiet = 1;
      }
    } else if (OwShopOpen(talk->line)) {
      if (back) {
        *talk = (OwTalk){0};
        v->quiet = 1;
      } else if (!OwRaidClosed(&g_ow.raids, g_ow.town.left, g_ow.clock) && ((press & 15) || in->cell || confirm)) {
        if (cell == kPackTab || cell == kPackTab + 1) {
          if (talk->line != kOwUpgrade) {
            talk->line = cell == kPackTab ? kOwBuy : kOwSell;
            talk->cursor = 0;
          }
          confirm = false;
        } else if (cell) {
          talk->cursor = cell - 1;
          confirm = false;
        }
        const OwNpc *npc = OwTownFind(&g_ow.town, talk->npc);
        uint32_t coins = g_ow.coins[p];
        OwTradeInput(talk, g_ow.seed, v, &g_ow.coins[p], (press & 1) - (press >> 1 & 1),
                     (press >> 2 & 1) - (press >> 3 & 1), confirm,
                     OwLevelDiscount(OwFolkLevel(player, npc)),
                     (OwMarket){&g_ow.dialogue, g_ow.clock / kOwDayFrames, g_ow.town.left, player, g_ow.story.beaten, OwFolkGoods(player, npc)});
        if (g_ow.coins[p] != coins) {
          OwFolkTraded(p);
          io_sound_ch3 = 1;  // A coin.
        } else if (confirm) io_sound_ch3 = 42;
      }
    } else if (click || back || (a->press & kOwActBreak)) {  // A line of talk goes on with a click anywhere.
      const OwNpc *npc = OwTownFind(&g_ow.town, talk->npc);
      if (talk->line == kOwGiveLine) {  // Yes hands it over; anything else is not yet.
        if (back || !click || !npc || !OwFolkGiveQuest(p, npc, talk)) talk->line = kOwLaterLine;
      }
      else if (talk->line >= kOwDoneLine && talk->line < kOwOpenLine && !back && npc) {
        int trust = OwFolkTrust(player, npc);  // What is open now.
        talk->line = trust == 1 ? kOwOpenLine + npc->role : kOwMoreLine;
        talk->voice = 0;
      }
      else if (back && talk->line != kOwInviteLine && talk->line != kOwJobLine)
        *talk = (OwTalk){0};
      else if (talk->line == kOwJobLine && click && !back) {
        *talk = (OwTalk){0};
        OwJobOpen(player, npc);
      }
      else if (talk->line == kOwInviteLine && click && !back && OwFolkInvite(player, npc)) {
        talk->line = kOwComingLine;
      } else {
        bool told = talk->line == kOwEggLine, asked = talk->line == kOwInviteLine || talk->line == kOwComingLine || talk->line == kOwJobLine;
        bool wished = talk->line >= kOwWishLine;
        OwTalkAdvance(talk, npc->role, OwStoryNextFort(g_ow.story.beaten));
        bool work = talk->line == kOwTradeLine || talk->line == kOwUpgradeLine || talk->line == kOwLiveLine || talk->line == kOwFortLine || talk->line == kOwGateLine;
        if (work && !asked && !told && !wished && OwFolkWish(p, npc, talk)) work = false;
        if (work && !asked && !told && OwFolkInviteTo(player, npc) >= 0) *talk = (OwTalk){talk->npc, kOwInviteLine, 0};
        if (work && !asked && OwTownOf(&g_ow.towns, g_ow.town.left) >= 0) *talk = (OwTalk){talk->npc, kOwJobLine, 0};
        if (talk->line == kOwGateLine && g_ow.story.gate_open) talk->line = kOwCastleLine;
        if (talk->line == kOwLiveLine && !told && EggWaits()) talk->line = kOwEggLine;
      }
      v->quiet = !talk->line;
    }
    if (talk->line || v->quiet) {
      if (!solo) player_xspeed = player_yspeed = 0;
      OwTakeInput(p);
      return;
    }
  }
  if (!was && !player_current_state) OwCarryInput(p);
  // Run held picks up a shell and letting go throws it, as in SMW. Break throws it too: a controller's run is a toggle.
  if (player_carrying_something_flag1 && !was && !player_current_state && (a->press & kOwActBreak)) {
    io_controller_hold1 &= ~0x40;
    a->used |= kOwActBreak;
    a->held &= ~kOwActBreak, a->press &= ~kOwActBreak;
  }
  if (!was && !v->quiet && !player_current_state && misc_game_mode == 20 && !wall &&
      (pad ? target.kind == kUseYoshi || target.kind == kUseNest : use) &&
      OwYoshiUse(p, pad ? &target : NULL)) {
    OwMineCancel(p);
    use = false;
    a->used |= kOwActPlace;
    a->held &= ~kOwActPlace, a->press &= ~kOwActPlace;
  }
  // A pad's trigger never enters the use path. Break still strikes switches.
  uint8_t action = a->press & kOwActBreak;
  if (use && (!aimed || target.kind == kUseFort || target.kind == kUseTravel || target.kind == kUseReturn))
    action |= kOwActPlace;
  if (!was && !v->quiet && !player_current_state &&
      action && OwFortInteract(p, action, target.kind == kUseFort ? target.index : -1)) {
    OwMineCancel(p);
    a->used |= a->held & (kOwActBreak | kOwActPlace);
    a->held &= ~a->used, a->press &= ~a->used;
  }
  if (in->slot && !was && !in->cell)
    OwInvSelect(v, (in->slot - 1) % kOwHotbar);
  if (tab >= 0 && tab < 2) {
    if (tab != v->page) OwPackCancel(&a->pack);
    if (tab && !v->page) OwPackStation(v, &a->pack, kStationNone);
    v->page = tab;
  } else if ((a->press & (kOwActInv | kOwActCraft)) && !player_current_state) {
    int page = !!(a->press & kOwActCraft);
    if (was && v->page == page) LeavePack(p);
    else {
      OwPackCancel(&a->pack);
      v->open = 1;
      if (page) OwPackStation(v, &a->pack, kStationNone);
      v->page = page;
    }
  } else if (was) {
    bool cloak = OwWears(v, kOwItemEmberCloak);
    PackInput(p, in, press, confirm, spin, use);
    if (cloak && !OwWears(v, kOwItemEmberCloak) && OwOnLava(p))
      timer_player_hurt = 127;  // Time to get out, or to put it on again.
  }
  if (was || v->open || v->quiet) {  // The close frame and the frames until jump is up reach the game as no input.
    OwTakeInput(p);
    return;
  }
  if (!player_current_state && misc_game_mode == 20 && !g_ow.arena) {
    int x = g_ow.window_x0 + OwTileOf((int16)player_xpos + 8);
    int y = g_ow.window_y0 + OwTileOf((int16)player_ypos + 24);
    int taken = OwCollect(&g_ow.satchels, v, player, x, y, g_ow.clock);
    if (taken) {
      io_sound_ch1 = 15;
      if (OwHurtLog()) printf("ow pickup p%d x%d at %d,%d\n", player, taken, x, y), fflush(stdout);
    }
    if (a->press & kOwActDrop) {
      a->drop_slot = OwHandSlot(v), a->drop_item = OwInvSelectedItem(v);
      a->drop_frames = 1;
    } else if (a->drop_frames) {
      if (a->drop_slot != OwHandSlot(v) || a->drop_item != OwInvSelectedItem(v))
        a->drop_frames = 0;
      else if (!(a->held & kOwActDrop) || ++a->drop_frames == kDropHold) {
        int front = x + (player_facing_direction & 1 ? 1 : -1);
        if (!OwPassable(OwTileAt(front, y - g_ow.window_y0))) front = x;
        SettleSatchel(&front, &y);
        int n = OwDrop(&g_ow.satchels, v, player, front, y, g_ow.clock, a->drop_frames == kDropHold);
        if (n && OwHurtLog()) printf("ow drop p%d x%d at %d,%d\n", player, n, front, y), fflush(stdout);
        a->drop_frames = 0;
      }
    }
  } else {
    a->drop_frames = 0;
  }
  // Latch the held item's use until OwPlayerEdit runs with the updated position.
  uint8_t selected = OwInvSelectedItem(v), kind = OwItem(selected)->tool.kind;
  if (player_current_state || misc_game_mode != 20)
    return;
  if (kind == kToolBomb)
    g_ow.bombs[p].pending = (a->press & kOwActPlace) != 0;
  if (kind == kToolMelee || kind == kToolThrow) {
    if ((a->press & kOwActBreak) && !g_ow.swing[p].left) {
      bool down = io_controller_hold1 & 4;  // Ticket 160: only with Down held is a blow meant for a villager at peace.
      const OwNpc *npc = down ? OwVillagerAt(p, 16) : NULL;
      if (kind == kToolThrow)
        g_ow.throws[p].pending = selected | (down ? kOwThrowMeant : 0);
      else
        g_ow.swing[p] = (OwSwing){ .item = selected, .side = OwAimSide(p), .villager = npc ? npc->home + 1 : 0 }, io_sound_ch3 = 4;
    }
    a->press &= ~kOwActBreak;  // Held on after the blow, it mines, slowly.
  }
}
