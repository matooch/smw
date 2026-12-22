// Open-world save file glue (ticket 022). Saving copies the store and flushes the window into the copy, so the live
// world (g_ow) is not touched: nothing a rollback or the hash could see changes.
#include "ow_saveio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "ow_mode.h"
#include "ow_zones.h"
#include "ow_level.h"
#include "ow_save.h"
#include "common_cpu_infra.h"
#include "smw_rtl.h"
#include "variables.h"

enum { kOwMaxPendRegions = 4096 };  // Regions one save pass handles; more dirty ones wait for the next save.

void MkDir(const char *s);  // main.c

static bool g_joiner, g_tried, g_have, g_spawn, g_installed;
static OwSaveData g_loaded;
static OwWorldEdits g_loaded_store;  // The parsed save's edits; moved into g_ow.edits at the first OwSaveBoot.
static uint8_t *g_blob;              // The bundle (ticket 107): world.dat and every region file, what a joiner is sent.
static size_t g_blob_size;
static int32_t (*g_files)[2];        // Regions that have a file now (and in world.dat's list).
static uint32_t g_nfiles, g_capfiles;
static int32_t g_prev_pend[kOwMaxPendRegions][2];  // Regions the last save wrote with unflushed window edits in them.
static uint32_t g_nprev;

void OwSaveSetJoiner(bool joiner) { g_joiner = joiner; }

static void Dir(char *p, size_t n) { snprintf(p, n, "saves/ow_%llu", (unsigned long long)g_ow.seed); }
static void WorldPath(char *p, size_t n) { Dir(p, n); size_t l = strlen(p); snprintf(p + l, n - l, "/world.dat"); }
static void RegionPath(char *p, size_t n, int rx, int ry) { Dir(p, n); size_t l = strlen(p); snprintf(p + l, n - l, "/r_%d_%d.dat", rx, ry); }

// The whole file in a malloc'd buffer, or NULL (n = 0 if it does not exist, n = 1 if it could not be read).
static uint8_t *ReadFile(const char *path, size_t *n) {
  FILE *f = fopen(path, "rb");
  *n = 0;
  if (!f)
    return NULL;
  fseek(f, 0, SEEK_END);
  long size = ftell(f);
  fseek(f, 0, SEEK_SET);
  uint8_t *buf = size >= 0 ? malloc((size_t)size + 1) : NULL;
  if (!buf || fread(buf, 1, (size_t)size, f) != (size_t)size) {
    free(buf), fclose(f), *n = 1;
    return NULL;
  }
  fclose(f);
  *n = (size_t)size;
  return buf;
}

// Writes via a temp file and a rename: a crash leaves the old file or the new one, never half.
static bool WriteFile(const char *path, const uint8_t *p, size_t n) {
  char tmp[160];
  snprintf(tmp, sizeof(tmp), "%s.tmp", path);
  FILE *f = fopen(tmp, "wb");
  if (!f)
    return false;
  bool ok = fwrite(p, 1, n, f) == n && fflush(f) == 0;
  ok = fclose(f) == 0 && ok;
#ifdef _WIN32
  if (ok)
    remove(path);  // Windows rename does not replace; the gap is the only non-atomic moment.
#endif
  if (!ok || rename(tmp, path) != 0) {
    remove(tmp);
    return false;
  }
  return true;
}

static void SetHaveFile(int rx, int ry, bool have) {
  for (uint32_t i = 0; i < g_nfiles; i++)
    if (g_files[i][0] == rx && g_files[i][1] == ry) {
      if (!have)
        g_files[i][0] = g_files[g_nfiles - 1][0], g_files[i][1] = g_files[g_nfiles - 1][1], g_nfiles--;
      return;
    }
  if (!have)
    return;
  if (g_nfiles == g_capfiles) {
    g_capfiles = g_capfiles ? g_capfiles * 2 : 64;
    g_files = realloc(g_files, g_capfiles * sizeof(*g_files));
    if (!g_files)
      exit(1);
  }
  g_files[g_nfiles][0] = rx, g_files[g_nfiles][1] = ry, g_nfiles++;
}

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

// Writes the region (rx, ry) as the store holds it plus pend; removes the file when it has no edits.
static bool WriteRegion(int rx, int ry, const OwPend *pend, uint32_t npend) {
  static OwEdit ed[kOwRegionMaxEdits];
  static uint8_t buf[kOwRegionFileMax];
  char path[160];
  RegionPath(path, sizeof(path), rx, ry);
  uint32_t n = OwStoreRegionEdits(&g_ow.edits, pend, npend, rx, ry, ed);
  if (!n) {
    remove(path);
    SetHaveFile(rx, ry, false);
    return true;
  }
  if (!WriteFile(path, buf, OwRegionSerialise(g_ow.seed, rx, ry, ed, n, buf, sizeof(buf)))) {
    fprintf(stderr, "Open world: could not save %s\n", path);
    return false;
  }
  SetHaveFile(rx, ry, true);
  return true;
}

static bool WriteWorld(const OwSaveData *d) {
  size_t cap = kOwWorldFileMax + (size_t)d->nregions * 8;
  uint8_t *buf = malloc(cap);
  char path[160];
  WorldPath(path, sizeof(path));
  bool ok = buf && WriteFile(path, buf, OwSaveSerialise(d, buf, cap));
  free(buf);
  if (!ok)
    fprintf(stderr, "Open world: could not save %s\n", path);
  return ok;
}

// Version 4 saves (one file) become the folder format, then load the normal way; the old file is kept as .v4.
static void ConvertV4(void) {
  char old[80];
  snprintf(old, sizeof(old), "saves/ow_%llu.sav", (unsigned long long)g_ow.seed);
  size_t n;
  uint8_t *buf = ReadFile(old, &n);
  if (!buf)
    return;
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
  char dir[64], to[90];
  Dir(dir, sizeof(dir));
  MkDir("saves"), MkDir(dir);
  for (int ry = 0; ry < kOwWorldRows / kOwRegionTiles; ry++)
    for (int rx = 0; rx < 2048 / kOwRegionTiles; rx++) {
      static OwEdit part[kOwV4MaxEdits];
      static uint8_t out[5 + 1 + 8 + 4 + 4 + 4 + kOwV4MaxEdits * 3 + 4];
      uint32_t k = 0;
      for (uint32_t i = 0; i < count; i++)
        if (OwRegionOf(edits[i].x) == rx && OwRegionOf(edits[i].y) == ry)
          part[k++] = edits[i];
      if (!k)
        continue;
      char path[160];
      RegionPath(path, sizeof(path), rx, ry);
      if (!WriteFile(path, out, OwRegionSerialise(g_ow.seed, rx, ry, part, k, out, sizeof(out))))
        return fprintf(stderr, "Open world: could not convert %s\n", old), (void)0;
      SetHaveFile(rx, ry, true);
    }
  d.regions = g_files, d.nregions = g_nfiles;
  if (!WriteWorld(&d))
    return;
  snprintf(to, sizeof(to), "%s.v4", old);
  rename(old, to);
  g_nfiles = 0;
  fprintf(stderr, "Open world: converted %s (%u edits) to %s/, the old file is kept as %s\n", old, (unsigned)count, dir, to);
}

// Reads the folder into a bundle; NULL if there is none or it is refused (then it is set aside).
static uint8_t *ReadFolder(size_t *size) {
  char path[160], dir[64];
  Dir(dir, sizeof(dir));
  WorldPath(path, sizeof(path));
  size_t n;
  uint8_t *world = ReadFile(path, &n);
  if (!world) {
    if (n)
      fprintf(stderr, "Open world: could not read %s (starting a fresh world)\n", path);
    return NULL;
  }
  OwSaveData d;
  const char *why = OwSaveParse(world, n, g_ow.seed, &d);
  if (why) {
    fprintf(stderr, "Open world: ignoring %s: %s (starting a fresh world)\n", path, why);
    free(world);
    MoveAside(dir);
    return NULL;
  }
  size_t cap = 5 + 4 + n, used;
  uint8_t *bundle = malloc(cap);
  used = OwBundleStart(bundle);
  used = OwBundleAdd(bundle, used, world, n);
  free(world);
  for (uint32_t i = 0; i < d.nregions; i++) {
    RegionPath(path, sizeof(path), d.regions[i][0], d.regions[i][1]);
    size_t m;
    uint8_t *r = ReadFile(path, &m);
    if (!r) {
      fprintf(stderr, "Open world: %s is missing or unreadable (starting a fresh world)\n", path);
      free(bundle);
      OwSaveFree(&d);
      MoveAside(dir);
      return NULL;
    }
    bundle = realloc(bundle, used + 4 + m);
    used = OwBundleAdd(bundle, used, r, m);
    free(r);
  }
  OwSaveFree(&d);
  *size = used;
  return bundle;
}

const uint8_t *OwSaveStartBlob(size_t *size) {
  if (g_joiner || !g_ow.active)
    return NULL;
  if (!g_tried) {
    g_tried = true;
    ConvertV4();
    size_t n;
    uint8_t *bundle = ReadFolder(&n);
    if (bundle) {
      if (!Accept(bundle, n, "the saved world")) {
        char dir[64];
        Dir(dir, sizeof(dir));
        MoveAside(dir);
      }
      free(bundle);
    }
  }
  *size = g_blob_size;
  return g_have ? g_blob : NULL;
}

bool OwSaveSetStartBlob(const uint8_t *p, size_t n) {
  g_tried = true;
  return !n || Accept(p, n, "the host's save");
}

const OwSaveData *OwSavedPlayers(void) { return g_have ? &g_loaded : NULL; }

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
    g_nfiles = 0;
    for (uint32_t i = 0; i < g_loaded.nregions; i++)
      SetHaveFile(g_loaded.regions[i][0], g_loaded.regions[i][1], true);
  }
  g_ow.chests.table = g_loaded.chests;
  g_ow.claims = g_loaded.claims;
  g_ow.no_build = g_loaded.no_build;
  g_ow.puzzle = g_loaded.puzzle;
  g_ow.raids = g_loaded.raids;
  g_ow.refill = g_loaded.refill;  // Ticket 132: the coin block refill table comes back with the world (empty from a v10 save).
  g_ow.beds = g_loaded.beds;      // Ticket 133: the bed respawn points come back with the world (invalid from a v11 save).
  g_ow.story.found = g_loaded.found;
  g_ow.story.beaten = g_loaded.beaten;
  g_ow.story.castle_open = g_loaded.castle_open;
  g_ow.story.gate_open = g_loaded.gate_open;
  g_ow.story.bowser_beaten = g_loaded.bowser_beaten;
  g_ow.story.minis = g_loaded.minis;
  memcpy(g_ow.story.rewards, g_loaded.rewards, sizeof(g_loaded.rewards));
  g_ow.dialogue = g_loaded.dialogue;
  memcpy(g_ow.inv, g_loaded.inv, sizeof(g_ow.inv));
  for (int p = 0; p < 4; p++) {
    g_ow.story.keys[p] = g_loaded.player[p].keys;
    g_ow.coins[p] = g_loaded.player[p].coins;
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

void OwSaveWrite(void) {
  if (g_joiner || !g_ow.active || !g_ow.booted || misc_game_mode != 20)
    return;
  static OwSaveData d;
  static OwPend pend[kOwMaxPend];
  static int32_t reg[kOwMaxPendRegions][2];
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
  d.puzzle = g_ow.puzzle;
  d.raids = g_ow.raids;
  d.refill = g_ow.refill;  // Ticket 132: the coin block refill table saves with the world.
  d.beds = g_ow.beds;      // Ticket 133: the bed respawn points save with the world.
  d.dialogue = g_ow.dialogue;
  memcpy(d.inv, g_ow.inv, sizeof(d.inv));
  for (int p = 0; p < 4; p++) {
    d.player[p].coins = g_ow.coins[p];
    d.hp[p] = g_ow.hp[p].hp;         // Ticket 029: HP saves with the world.
  }
  if (g_ow_zones) OwZonesExport(&d);
  // A fight is never saved: its players are at the lantern and the gate is open.
  int bx, by;
  for (int p = 0; p < 4; p++)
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
  memcpy(d.rewards, g_ow.story.rewards, sizeof(d.rewards));
  for (int p = 0; p < 4; p++)
    d.player[p].keys = g_ow.story.keys[p];
  for (int p = 0; p < 4; p++) {
    OwInvReturnHeld(&d.inv[p]);      // A stack held by the inventory screen goes back in its slots.
  }
  // Ticket 107: the window's unflushed edits are written without touching the store (nothing a rollback or the hash sees
  // changes). Candidates: regions the store marked dirty, regions with unflushed edits, and those the last save wrote with some.
  uint32_t np = g_ow_zones ? 0 : OwWindowPending(pend), nr = OwStoreDirtyRegions(&g_ow.edits, reg, kOwMaxPendRegions);
  for (int i = 0; np < kOwMaxPend && OwBossGateTile(i, &bx, &by); i++)
    pend[np++] = (OwPend){.x = bx, .y = by, .tile = kMatAir};
  static int32_t now_pend[kOwMaxPendRegions][2];
  uint32_t nnow = 0;
  for (uint32_t i = 0; i < np + g_nprev; i++) {
    int32_t r[2] = { i < np ? OwRegionOf(pend[i].x) : g_prev_pend[i - np][0], i < np ? OwRegionOf(pend[i].y) : g_prev_pend[i - np][1] };
    uint32_t k = 0;
    while (k < nr && !(reg[k][0] == r[0] && reg[k][1] == r[1]))
      k++;
    if (k == nr && nr < kOwMaxPendRegions)
      reg[nr][0] = r[0], reg[nr][1] = r[1], nr++;
    if (i < np) {
      for (k = 0; k < nnow && !(now_pend[k][0] == r[0] && now_pend[k][1] == r[1]); k++) {}
      if (k == nnow && nnow < kOwMaxPendRegions)
        now_pend[nnow][0] = r[0], now_pend[nnow][1] = r[1], nnow++;
    }
  }
  char dir[64];
  Dir(dir, sizeof(dir));
  MkDir("saves"), MkDir(dir);  // The folders may have been removed since the start.
  uint32_t written = 0;
  for (uint32_t i = 0; i < nr; i++) {
    if (!WriteRegion(reg[i][0], reg[i][1], pend, np))
      return;
    OwStoreClearDirty(&g_ow.edits, reg[i][0], reg[i][1]);
    written++;
  }
  memcpy(g_prev_pend, now_pend, nnow * sizeof(*g_prev_pend)), g_nprev = nnow;
  d.regions = g_files, d.nregions = g_nfiles;
  if (!WriteWorld(&d))
    return;
  fprintf(stderr, "Open world: saved %llu stored edits + %u in the window (%u regions written, %u have files) to %s/, window %d,%d, pos %d,%d, p0 slots %dx%d %dx%d\n", (unsigned long long)g_ow.edits.count, (unsigned)np, (unsigned)written, (unsigned)g_nfiles, dir,
          d.window_x0, d.window_y0, d.xpos, d.ypos,
          d.inv[0].item[0], d.inv[0].count[0], d.inv[0].item[1], d.inv[0].count[1]);
}

bool OwCheckChestSave(void) {
  char path[96];
  WorldPath(path, sizeof(path));
  size_t n;
  uint8_t *bytes = ReadFile(path, &n);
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
