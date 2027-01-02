// Saving overlays pending window edits on the serialized regions. Only disk bookkeeping
// changes on success, leaving rollback and the gameplay hash untouched.
#include "ow_saveio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "ow_mode.h"
#include "ow_zones.h"
#include "ow_level.h"
#include "ow_disk.h"
#include "ow_world.h"
#include "common_cpu_infra.h"
#include "smw_rtl.h"
#include "variables.h"

// Even a misaligned window touches at most this many regions.
enum { kOwMaxPendRegions = (kOwWindowW / kOwRegionTiles + 2) * (kOwWindowH / kOwRegionTiles + 2) };

void MkDir(const char *s);  // main.c

static bool g_joiner, g_tried, g_have, g_spawn, g_installed;
static OwSaveData g_loaded;
static OwWorldEdits g_loaded_store;  // The parsed save's edits; moved into g_ow.edits at the first OwSaveBoot.
static uint8_t *g_blob;              // The bundle (ticket 107): world.dat and every region file, what a joiner is sent.
static size_t g_blob_size;
static OwDisk g_disk;
static int32_t g_prev_pend[kOwMaxPendRegions][2];  // Regions the last save wrote with unflushed window edits in them.
static uint32_t g_nprev;

void OwSaveSetJoiner(bool joiner) { g_joiner = joiner; }
static int g_choice = -1, g_new_rules = kOwRulesNow;
static bool g_new_slopes;
void OwSaveChooseWorld(int rules, bool slopes) {
  g_new_rules = rules | (kOwRulesNow & ~7);
  g_new_slopes = slopes;
}
void OwSaveChooseDifficulty(int difficulty) { g_choice = difficulty; }
int OwSaveChosenDifficulty(void) { return g_choice; }

static void Dir(char *p, size_t n) { snprintf(p, n, "saves/ow_%llu", (unsigned long long)g_ow.seed); }
static void WorldPath(char *p, size_t n) { Dir(p, n); size_t l = strlen(p); snprintf(p + l, n - l, "/world.dat"); }

static bool Accept(const uint8_t *p, size_t n, const char *from) {
  OwStoreFree(&g_loaded_store);
  const char *why = OwBundleParse(p, n, g_ow.seed, &g_loaded, &g_loaded_store);
  if (why) {
    fprintf(stderr, "Open world: ignoring %s: %s (starting a fresh world)\n", from, why);
    OwStoreFree(&g_loaded_store);
    return false;
  }
  free(g_blob);
  g_blob = malloc(n);
  if (!g_blob)
    exit(1);
  memcpy(g_blob, p, n);
  g_blob_size = n;
  g_have = true;
  return true;
}

// A file or folder we refuse is kept as .bad (or .bad1 ...): the fresh world's save would otherwise overwrite it.
static void MoveAside(const char *path) {
  char to[180];
  for (int i = 0; i < 10; i++) {
    snprintf(to, sizeof(to), i ? "%s.bad%d" : "%s.bad", path, i);
    FILE *f = fopen(to, "rb");
    if (f)
      fclose(f);
    else if (rename(path, to) == 0)
      return fprintf(stderr, "Open world: kept the refused file as %s\n", to), (void)0;
    else
      break;
  }
  fprintf(stderr, "Open world: could not set %s aside; the next save will replace it\n", path);
}

// Version 4 saves (one file) become the folder format, then load the normal way; the old file is kept as .v4.
static void ConvertV4(void) {
  char old[80];
  snprintf(old, sizeof(old), "saves/ow_%llu.sav", (unsigned long long)g_ow.seed);
  size_t n;
  uint8_t *buf = OwDiskReadBytes(old, &n);
  if (!buf) {
    if (n) g_disk.source = kDiskBlocked;
    return;
  }
  static OwEdit edits[kOwV4MaxEdits];
  OwSaveData d;
  uint32_t count;
  const char *why = OwSaveParseV4(buf, n, g_ow.seed, &d, edits, &count);
  free(buf);
  if (why) {
    fprintf(stderr, "Open world: ignoring %s: %s (starting a fresh world)\n", old, why);
    MoveAside(old);
    return;
  }
  OwWorldEdits store = {0};
  int32_t regions[2048 / kOwRegionTiles * (kOwWorldRows / kOwRegionTiles)][2];
  for (uint32_t i = 0; i < count; i++)
    OwStoreSet(&store, edits[i].x, edits[i].y, edits[i].tile);
  uint32_t nr = OwStoreDirtyRegions(&store, regions, sizeof(regions) / sizeof(*regions));
  MkDir("saves"), MkDir(g_disk.dir);
  bool ok = OwDiskSave(&g_disk, &d, &store, NULL, 0, regions, nr);
  OwStoreFree(&store);
  if (!ok) {
    g_disk.source = kDiskBlocked;
    Warning("Could not convert the old world. The original save is unchanged.");
    return;
  }
  char to[90];
  snprintf(to, sizeof(to), "%s.v4", old);
  if (rename(old, to)) fprintf(stderr, "Open world: kept original at %s\n", old);
  fprintf(stderr, "Open world: converted %s (%u edits) to %s/\n", old, (unsigned)count, g_disk.dir);
}

const uint8_t *OwSaveStartBlob(size_t *size) {
  if (g_joiner || !g_ow.active)
    return NULL;
  if (!g_tried) {
    g_tried = true;
    Dir(g_disk.dir, sizeof(g_disk.dir));
    g_blob = OwDiskLoad(&g_disk, g_ow.seed, &g_blob_size, &g_loaded, &g_loaded_store);
    if (g_disk.source == kDiskEmpty) {
      ConvertV4();
      if (g_disk.source == kDiskCurrent)
        g_blob = OwDiskLoad(&g_disk, g_ow.seed, &g_blob_size, &g_loaded, &g_loaded_store);
    }
    g_have = g_blob != NULL;
    if (g_disk.source == kDiskBlocked)
      fprintf(stderr, "Open world: no readable save, preserving existing files\n");
  }
  *size = g_blob_size;
  return g_have ? g_blob : NULL;
}

bool OwSaveSetStartBlob(const uint8_t *p, size_t n) {
  g_tried = true;
  return !n || Accept(p, n, "the host's save");
}

const OwSaveData *OwSavedPlayers(void) { return g_have ? &g_loaded : NULL; }

int OwSaveRules(void) {
  size_t n;
  OwSaveStartBlob(&n);
  if (g_have)
    return g_loaded.rules;
  if (g_joiner)
    return g_ow.rules;
  // SMW_OW_RULES=n (debug) sets a new world's number. Old scripts keep 0, so that they stay as they were.
  const char *rules = getenv("SMW_OW_RULES"), *start = getenv("SMW_OW_START");
  if (rules)
    return atoi(rules) & 255;
  return getenv("SMW_OW_SCRIPT") && !(start && atoi(start)) ? 0 : g_new_rules;
}

uint8_t OwSaveRules2(void) {
  size_t n;
  OwSaveStartBlob(&n);
  if (g_have) return g_loaded.rules2;
  if (g_joiner) return g_ow.rules2;
  const char *s = getenv("SMW_OW_SLOPES");
  return (s ? !strcmp(s, "1") : g_new_slopes) ? kOwSlopes : 0;
}

void OwSaveBoot(void) {
  size_t n;
  OwSaveStartBlob(&n);  // A host reads the file here if the start packet did not already; a joiner has its blob or none.
  if (!g_have)
    return;
  g_ow.window_x0 = g_loaded.window_x0;
  g_ow.window_y0 = g_loaded.window_y0;
  if (!g_installed) {  // Once: a rollback to before the boot runs this again, and the store then already holds the world.
    g_installed = true;
    g_ow.edits = g_loaded_store;
    memset(&g_loaded_store, 0, sizeof(g_loaded_store));
  }
  g_ow.chests.table = g_loaded.chests;
  g_ow.claims = g_loaded.claims;
  g_ow.no_build = g_loaded.no_build;
  g_ow.forts = g_loaded.forts;
  g_ow.satchels = g_loaded.satchels;
  if (g_choice >= 0) g_ow.satchels.difficulty = g_choice;
  g_ow.farm = g_loaded.farm;
  g_ow.map.explored = g_loaded.explored;
  g_ow.wells = g_loaded.wells;
  g_ow.towns = g_loaded.towns;
  g_ow.jobs = g_loaded.jobs;
  g_ow.plans = g_loaded.plans;
  g_ow.flow = g_loaded.flow;
  g_ow.quests = g_loaded.quests;
  g_ow.settle = g_loaded.settle;
  memcpy(g_ow.lesson, g_loaded.lesson, sizeof(g_ow.lesson));
  g_ow.rules = g_loaded.rules;
  g_ow.rules2 = g_loaded.rules2;
  g_ow.pvp = g_loaded.pvp;
  OwWorldSetRules(g_ow.rules);
  g_ow.raids = g_loaded.raids;
  g_ow.refill = g_loaded.refill;  // Ticket 132: the coin block refill table comes back with the world (empty from a v10 save).
  g_ow.beds = g_loaded.beds;      // Ticket 133: the bed respawn points come back with the world (invalid from a v11 save).
  g_ow.story.found = g_loaded.found;
  g_ow.story.beaten = g_loaded.beaten;
  g_ow.story.castle_open = g_loaded.castle_open;
  g_ow.story.gate_open = g_loaded.gate_open;
  g_ow.story.bowser_beaten = g_loaded.bowser_beaten;
  g_ow.story.minis = g_loaded.minis;
  g_ow.story.last_key = g_loaded.last_key;
  g_ow.story.key_clock = g_loaded.key_clock;
  g_ow.story.pipe_x = g_loaded.pipe_x;
  memcpy(g_ow.story.light_day, g_loaded.light_day, sizeof(g_loaded.light_day));
  memcpy(g_ow.story.won_day, g_loaded.won_day, sizeof(g_loaded.won_day));
  memcpy(g_ow.story.rewards, g_loaded.rewards, sizeof(g_loaded.rewards));
  g_ow.dialogue = g_loaded.dialogue;
  uint8_t spare = g_ow.folks.spare;  // The host's setting, not the world's.
  g_ow.folks = g_loaded.folks;
  g_ow.folks.spare = spare;
  g_ow.yoshis = g_loaded.yoshis;
  for (int i = 0; i < kYoshiMax; i++)  // Whoever rode it may not be back: it stands beside them.
    if (g_ow.yoshis.rec[i].place == kYoshiRidden) g_ow.yoshis.rec[i].place = kYoshiOut;
  memcpy(g_ow.inv, g_loaded.inv, sizeof(g_ow.inv));
  for (int p = 0; p < kOwPlayers; p++) {
    g_ow.story.keys[p] = g_loaded.player[p].keys;
    g_ow.coins[p] = g_loaded.player[p].coins;
    g_ow.hp[p].max = g_loaded.hp_max[p];  // Ticket 216.
    g_ow.hp[p].hp = g_loaded.hp[p];  // Ticket 029: HP comes back with the world (armor does not save).
  }
  g_ow.clock = g_loaded.clock;       // Ticket 049: the day/night clock comes back with the world (0 from a v1/v2 save).
  g_spawn = true;
  fprintf(stderr, "Open world: loaded %llu edits in %u regions, window %d,%d, pos %d,%d, p0 slots %dx%d %dx%d equip %d hp %d\n", (unsigned long long)g_ow.edits.count, (unsigned)g_loaded.nregions, g_loaded.window_x0, g_loaded.window_y0, g_loaded.xpos, g_loaded.ypos,
          g_ow.inv[0].item[0], g_ow.inv[0].count[0], g_ow.inv[0].item[1], g_ow.inv[0].count[1], g_ow.inv[0].equip, g_ow.hp[0].hp);
}

void OwSaveBootDone(void) { g_spawn = false; }

bool OwSaveSpawn(uint16_t *x, uint16_t *y) {
  if (!g_spawn)
    return false;
  *x = g_loaded.xpos, *y = g_loaded.ypos;
  return true;
}

void OwSaveReset(void) {
  if (g_have) OwSaveFree(&g_loaded);
  OwStoreFree(&g_loaded_store);
  free(g_blob);
  g_blob = NULL;
  g_blob_size = g_nprev = 0;
  memset(&g_disk, 0, sizeof(g_disk));
  g_joiner = g_tried = g_have = g_spawn = g_installed = false;
}

bool OwSaveReady(void) {
  return !g_joiner && g_ow.active && g_ow.booted && (misc_game_mode == 20 || (g_ow_zones && OwZonesReady()));
}

bool OwSaveWrite(void) {
  if (!OwSaveReady())
    return false;
  static OwSaveData d;
  static OwPend pend[kOwMaxPend];
  memset(&d, 0, sizeof(d));
  d.seed = g_ow.seed;
  d.window_x0 = g_ow.window_x0;
  d.window_y0 = g_ow.window_y0;
  d.xpos = *(uint16 *)SmwPlayerCtxByte(0, &player_xpos);
  d.ypos = *(uint16 *)SmwPlayerCtxByte(0, &player_ypos);
  d.clock = g_ow.clock;  // Ticket 049: the day/night clock saves with the world.
  d.chests = g_ow.chests.table;
  d.claims = g_ow.claims;
  d.no_build = g_ow.no_build;
  d.forts = g_ow.forts;
  d.satchels = g_ow.satchels;
  d.farm = g_ow.farm;
  d.explored = g_ow.map.explored;
  d.wells = g_ow.wells;
  d.towns = g_ow.towns;
  d.jobs = g_ow.jobs;
  d.plans = g_ow.plans;
  d.flow = g_ow.flow;
  d.quests = g_ow.quests;
  d.settle = g_ow.settle;
  memcpy(d.lesson, g_ow.lesson, sizeof(d.lesson));
  d.rules = g_ow.rules;
  d.rules2 = g_ow.rules2;
  d.pvp = g_ow.pvp;
  d.raids = g_ow.raids;
  d.refill = g_ow.refill;  // Ticket 132: the coin block refill table saves with the world.
  d.beds = g_ow.beds;      // Ticket 133: the bed respawn points save with the world.
  d.dialogue = g_ow.dialogue;
  d.folks = g_ow.folks;
  d.yoshis = g_ow.yoshis;
  memcpy(d.inv, g_ow.inv, sizeof(d.inv));
  for (int p = 0; p < kOwPlayers; p++) {
    d.player[p].coins = g_ow.coins[p];
    d.hp[p] = g_ow.hp[p].hp;         // Ticket 029: HP saves with the world.
    d.hp_max[p] = OwHpMax(&g_ow.hp[p]);
  }
  if (g_ow_zones) OwZonesExport(&d);
  else if (OwSavedPlayers())  // Ticket 215: played alone, the others keep their place for next time.
    for (int p = 1; p < kOwPlayers; p++) {
      d.player[p] = OwSavedPlayers()->player[p];
      d.player[p].coins = g_ow.coins[p];
    }
  // A fight is never saved: its players are at the lantern and the gate is open.
  int bx, by;
  for (int p = 0; p < kOwPlayers; p++)
    if (OwBossSavedPlace(p, &bx, &by)) {
      d.player[p].x = bx - d.player[p].x0 * 16, d.player[p].y = by - d.player[p].y0 * 16;
      if (p == 0) d.xpos = bx - d.window_x0 * 16, d.ypos = by - d.window_y0 * 16;
    }
  d.found = g_ow.story.found;
  d.beaten = g_ow.story.beaten;
  d.castle_open = g_ow.story.castle_open;
  d.gate_open = g_ow.story.gate_open;
  d.bowser_beaten = g_ow.story.bowser_beaten;
  d.minis = g_ow.story.minis;
  d.last_key = g_ow.story.last_key;
  d.key_clock = g_ow.story.key_clock;
  d.pipe_x = g_ow.story.pipe_x;
  memcpy(d.light_day, g_ow.story.light_day, sizeof(d.light_day));
  memcpy(d.won_day, g_ow.story.won_day, sizeof(d.won_day));
  memcpy(d.rewards, g_ow.story.rewards, sizeof(d.rewards));
  for (int p = 0; p < kOwPlayers; p++)
    d.player[p].keys = g_ow.story.keys[p];
  for (int p = 0; p < kOwPlayers; p++) {
    OwInvReturnHeld(&d.inv[p]);      // A stack held by the inventory screen goes back in its slots.
  }
  // Ticket 107: the window's unflushed edits are written without touching the store (nothing a rollback or the hash sees
  // changes). Candidates: regions the store marked dirty, regions with unflushed edits, and those the last save wrote with some.
  uint32_t np = g_ow_zones ? 0 : OwWindowPending(pend);
  uint32_t cap = g_ow.edits.chunks + 2 * kOwMaxPendRegions;
  int32_t (*reg)[2] = malloc((size_t)cap * sizeof(*reg));
  if (!reg) {
    Warning("Could not save the world. Out of memory.");
    return false;
  }
  uint32_t nr = OwStoreDirtyRegions(&g_ow.edits, reg, cap);
  for (int i = 0; np < kOwMaxPend && OwBossGateTile(i, &bx, &by); i++)
    pend[np++] = (OwPend){.x = bx, .y = by, .tile = kMatAir};
  static int32_t now_pend[kOwMaxPendRegions][2];
  uint32_t nnow = 0;
  for (uint32_t i = 0; i < np + g_nprev; i++) {
    int32_t r[2] = { i < np ? OwRegionOf(pend[i].x) : g_prev_pend[i - np][0], i < np ? OwRegionOf(pend[i].y) : g_prev_pend[i - np][1] };
    uint32_t k = 0;
    while (k < nr && !(reg[k][0] == r[0] && reg[k][1] == r[1]))
      k++;
    if (k == nr)
      reg[nr][0] = r[0], reg[nr][1] = r[1], nr++;
    if (i < np) {
      for (k = 0; k < nnow && !(now_pend[k][0] == r[0] && now_pend[k][1] == r[1]); k++) {}
      if (k == nnow && nnow < kOwMaxPendRegions)
        now_pend[nnow][0] = r[0], now_pend[nnow][1] = r[1], nnow++;
    }
  }
  MkDir("saves"), MkDir(g_disk.dir);
  bool rebuilding = g_disk.source == kDiskBackup;
  if (!OwDiskSave(&g_disk, &d, &g_ow.edits, pend, np, reg, nr)) {
    free(reg);
    Warning("Could not save the world. Check the save folder, permissions and free space.");
    return false;
  }
  for (uint32_t i = 0; i < nr; i++)
    OwStoreClearDirty(&g_ow.edits, reg[i][0], reg[i][1]);
  free(reg);
  memcpy(g_prev_pend, now_pend, nnow * sizeof(*g_prev_pend)), g_nprev = nnow;
  fprintf(stderr, "Open world: saved %llu stored edits + %u in the window (%u regions written, %u have files) to %s/, window %d,%d, pos %d,%d, p0 slots %dx%d %dx%d\n", (unsigned long long)g_ow.edits.count, (unsigned)np, (unsigned)(rebuilding ? d.nregions : nr), (unsigned)d.nregions, g_disk.dir,
          d.window_x0, d.window_y0, d.xpos, d.ypos,
          d.inv[0].item[0], d.inv[0].count[0], d.inv[0].item[1], d.inv[0].count[1]);
  return true;
}

bool OwCheckChestSave(void) {
  char path[96];
  WorldPath(path, sizeof(path));
  size_t n;
  uint8_t *bytes = OwDiskReadBytes(path, &n);
  OwSaveData d;
  bool ok = bytes && !OwSaveParse(bytes, n, g_ow.seed, &d);
  free(bytes);
  if (!ok) return false;
  ok = d.chests.used == 1 && !memcmp(&d.chests, &g_ow.chests.table, sizeof(d.chests));
  for (int i = 0; i < kChestSlots; i++)
    if (d.chests.entries[0].count[i]) ok = false;
  OwSaveFree(&d);
  return ok;
}

void OwSaveTick(void) {
  static uint32_t last;
  static uint32_t period;  // SMW_OW_SAVE_SECS=n: test knob for the 5 minutes.
  if (!period)
    period = (getenv("SMW_OW_SAVE_SECS") ? (uint32_t)atoi(getenv("SMW_OW_SAVE_SECS")) : 300) * 1000;
  uint32_t now = SDL_GetTicks();
  if (period && now - last >= period) {
    last = now;
    OwSaveWrite();
  }
}
