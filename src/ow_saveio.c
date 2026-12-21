// Open-world save file glue (ticket 022). Saving copies the store and flushes the window into the copy, so the live
// world (g_ow) is not touched: nothing a rollback or the hash could see changes.
#include "ow_saveio.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <SDL.h>
#include "ow_mode.h"
#include "ow_level.h"
#include "ow_save.h"
#include "common_cpu_infra.h"
#include "smw_rtl.h"
#include "variables.h"

void MkDir(const char *s);  // main.c

static bool g_joiner, g_tried, g_have, g_spawn;
static OwSaveData g_loaded;
static uint8_t g_blob[kOwSaveMax];
static size_t g_blob_size;

void OwSaveSetJoiner(bool joiner) { g_joiner = joiner; }

static void Path(char *p, size_t n, const char *suffix) {
  snprintf(p, n, "saves/ow_%llu.sav%s", (unsigned long long)g_ow.seed, suffix);
}

static bool Accept(const uint8_t *p, size_t n, const char *from) {
  const char *why = OwSaveParse(p, n, g_ow.seed, &g_loaded);
  if (why) {
    fprintf(stderr, "Open world: ignoring %s: %s (starting a fresh world)\n", from, why);
    return false;
  }
  memcpy(g_blob, p, n);
  g_blob_size = n;
  g_have = true;
  return true;
}

// A file we refuse is kept as .bad (or .bad1 ...): the fresh world's save would otherwise overwrite it.
static void MoveAside(const char *path) {
  char to[80];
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

const uint8_t *OwSaveStartBlob(size_t *size) {
  if (g_joiner || !g_ow.active)
    return NULL;
  if (!g_tried) {
    g_tried = true;
    char path[64];
    Path(path, sizeof(path), "");
    FILE *f = fopen(path, "rb");
    if (f) {
      static uint8_t buf[kOwSaveMax + 1];  // One byte more than the largest save: longer files are refused by size.
      size_t n = fread(buf, 1, sizeof(buf), f);
      bool bad = ferror(f);
      fclose(f);
      if (bad)
        fprintf(stderr, "Open world: could not read %s (starting a fresh world)\n", path);
      else if (!Accept(buf, n, path))
        MoveAside(path);
    }
  }
  *size = g_blob_size;
  return g_have ? g_blob : NULL;
}

bool OwSaveSetStartBlob(const uint8_t *p, size_t n) {
  g_tried = true;
  return !n || Accept(p, n, "the host's save");
}

void OwSaveBoot(void) {
  size_t n;
  OwSaveStartBlob(&n);  // A host reads the file here if the start packet did not already; a joiner has its blob or none.
  if (!g_have)
    return;
  g_ow.window_x0 = g_loaded.window_x0;
  g_ow.window_y0 = g_loaded.window_y0;
  g_ow.edits = g_loaded.edits;
  memcpy(g_ow.inv, g_loaded.inv, sizeof(g_ow.inv));
  for (int p = 0; p < 4; p++)
    g_ow.hp[p].hp = g_loaded.hp[p];  // Ticket 029: HP comes back with the world (armor does not save).
  g_ow.clock = g_loaded.clock;       // Ticket 049: the day/night clock comes back with the world (0 from a v1/v2 save).
  g_spawn = true;
  fprintf(stderr, "Open world: loaded %u edits, window %d,%d, pos %d,%d, p0 slots %dx%d %dx%d equip %d hp %d\n", (unsigned)g_loaded.edits.count, g_loaded.window_x0, g_loaded.window_y0, g_loaded.xpos, g_loaded.ypos,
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
  static uint8_t buf[kOwSaveMax];
  memset(&d, 0, sizeof(d));
  d.seed = g_ow.seed;
  d.window_x0 = g_ow.window_x0;
  d.window_y0 = g_ow.window_y0;
  d.xpos = *(uint16 *)SmwPlayerCtxByte(0, &player_xpos);
  d.ypos = *(uint16 *)SmwPlayerCtxByte(0, &player_ypos);
  d.clock = g_ow.clock;  // Ticket 049: the day/night clock saves with the world.
  memcpy(d.inv, g_ow.inv, sizeof(d.inv));
  for (int p = 0; p < 4; p++) {
    d.hp[p] = g_ow.hp[p].hp;         // Ticket 029: HP saves with the world.
    OwInvReturnHeld(&d.inv[p]);      // A stack held by the inventory screen goes back in its slots.
  }
  if (!OwEditsSnapshot(&d.edits)) {
    fprintf(stderr, "Open world: world too full to save\n");
    return;
  }
  size_t n = OwSaveSerialise(&d, buf, sizeof(buf));
  char path[64], tmp[72];
  Path(path, sizeof(path), ""), Path(tmp, sizeof(tmp), ".tmp");
  MkDir("saves");  // Ticket 102: the folder may have been removed since the start (a failed write lost the quit save).
  FILE *f = fopen(tmp, "wb");
  if (!f) {
    fprintf(stderr, "Open world: could not write %s\n", tmp);
    return;
  }
  bool ok = n && fwrite(buf, 1, n, f) == n && fflush(f) == 0;
  ok = fclose(f) == 0 && ok;
#ifdef _WIN32
  if (ok)
    remove(path);  // Windows rename does not replace; the gap is the only non-atomic moment.
#endif
  if (!ok || rename(tmp, path) != 0) {  // Rename over the old file: a crash leaves the old one or the new one, never half.
    fprintf(stderr, "Open world: could not save %s\n", path);
    remove(tmp);
    return;
  }
  fprintf(stderr, "Open world: saved %u edits to %s, window %d,%d, pos %d,%d, p0 slots %dx%d %dx%d\n", (unsigned)d.edits.count, path,
          d.window_x0, d.window_y0, d.xpos, d.ypos,
          d.inv[0].item[0], d.inv[0].count[0], d.inv[0].item[1], d.inv[0].count[1]);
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
