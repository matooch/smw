// One rollback image per zone. The shared store is journalled once by OwStoreSet.
// Each window consumes changes since its own cursor before running its next frame.
#include "ow_zone_state.h"
#include "ow_save.h"
#include "ow_saveio.h"
#include <SDL.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ow_zones.h"
#include "ow_console.h"
#include "ow_craft.h"
#include "ow_arena.h"
#include "coop.h"
#include "ow_edit.h"
#include "ow_world.h"
#include "ow_village.h"
#include "ow_rebase.h"
#include "ow_rebasey.h"
#include "ow_level.h"
#include "ow_mode.h"
#include "ow_yoshi_game.h"
#include "common_cpu_infra.h"
#include "common_rtl.h"
#include "consts.h"
#include "funcs.h"
#include "smw_rtl.h"
#include "variables.h"
#include "util.h"
#include "snes/snes.h"
#include "snes/ppu.h"
#include "snes/cpu.h"
#include "snes/saveload.h"

enum {
  // Maximum co-op framing is 256x224 plus 16 zoom rows per side.
  // Reserve 64 px horizontally and 96 vertically for actors and camera motion.
  kSplitDx = kPpuXPixels + 2 * kLocalCoopZoomRows - 64,
  kSplitDy = kLocalCoopBaseRows + 2 * kLocalCoopZoomRows - 96,
  kMergeDx = kSplitDx / 2, kMergeDy = kSplitDy / 2,
  kSelfCheckPeriod = 300, kSelfCheckFrames = 60,
};

typedef struct Round { uint32_t inputs; uint16_t extra[kOwPlayers - 2]; uint8_t apu, here, pad[2]; OwPad ow[kOwPlayers]; } Round;

static Meta M;
static ByteArray g_blob[kMaxZones];
static int g_live = -1;       // The zone loaded in the game now; -1 when it is none of them.
static int g_running = -1;    // The zone being run (OwZonesNoteEdit's origin).
static bool g_applying;
bool g_ow_hidden_draw;
static const OwZonesHooks *g_hooks;
static Round g_last;
static const OwOrder *g_order;  // This round's, or NULL.
static int g_split;            // SMW_OW_SPLIT: 1 forces panes, 0 disables, unset follows occupied zones.
static int g_local;            // The player this machine shows (SMW_OW_ZONES_LOCAL).

// SMW_OW_ZONES_STATS=1: timings (ms) per round, printed every 600 rounds.
static bool g_stats, g_skipdraw, g_delta;  // SMW_OW_ZONES_STATS=2 also counts how much each frame changes a blob (slows the run).
static double g_t_save, g_t_load, g_t_run, g_t_draw, g_t_flush, g_t_topo, g_t_round;
static unsigned g_n_save, g_n_load, g_rounds, g_splits, g_merges, g_journal_applied, g_journal_skipped;
static size_t g_blob_size;

OwFrameStats g_ow_stats;

static double Now(void) {
  return 1000.0 * SDL_GetPerformanceCounter() / SDL_GetPerformanceFrequency();
}

double OwProfileTime(void) { return g_ow_stats.enabled ? Now() : 0; }

bool OwZonesOn(void) {
  if (!g_ow.active) return false;
  if (!g_ow_zones) {
    const char *enabled = getenv("SMW_OW_ZONES");
    if (enabled && !atoi(enabled)) return false;
    g_ow_zones = true;
    g_stats = getenv("SMW_OW_ZONES_STATS") != NULL;
    g_delta = g_stats && atoi(getenv("SMW_OW_ZONES_STATS")) == 2;
    g_skipdraw = !getenv("SMW_OW_ZONES_SKIPDRAW") || atoi(getenv("SMW_OW_ZONES_SKIPDRAW"));
    g_split = getenv("SMW_OW_SPLIT") ? !!atoi(getenv("SMW_OW_SPLIT")) : -1;
    g_local = getenv("SMW_OW_ZONES_LOCAL") ? atoi(getenv("SMW_OW_ZONES_LOCAL")) & (kOwPlayers - 1) : 0;
  }
  return true;
}

bool OwPrimaryZone(void) { return !g_ow_zones || g_running == 0; }

int OwZoneSlots(void) {
  return g_ow_zones && g_live >= 0 ? M.zone[g_live].nslots : g_simultaneous_players;
}

// Read existing world positions for the HUD without entering another zone.
bool OwZoneMapPosition(int player, int *x, int *y) {
  if (!g_ow_zones) {
    if (player >= (g_simultaneous_coop ? g_simultaneous_players : 1)) return false;
    *x = g_ow.window_x0 + (((int16_t)*(uint16 *)SmwPlayerCtxByte(player, &player_xpos) + 8) >> 4);
    *y = g_ow.window_y0 + (((int16_t)*(uint16 *)SmwPlayerCtxByte(player, &player_ypos) + 24) >> 4);
    return true;
  }
  for (int z = 0; z < kMaxZones; z++) {
    const ZoneMeta *m = &M.zone[z];
    if (!m->used) continue;
    for (int i = 0; i < m->nslots; i++)
      if (m->slot_player[i] == player) {
        *x = ((int64_t)m->wx[i] + 8) >> 4;
        *y = (m->wy[i] + 24) >> 4;
        return true;
      }
  }
  return false;
}

bool OwZoneInArena(int player) {
  for (int z = 0; z < kMaxZones; z++)
    for (int s = 0; M.zone[z].used && s < M.zone[z].nslots; s++)
      if (M.zone[z].slot_player[s] == player) return M.zone[z].arena != 0;
  return false;
}

int OwZoneLocalPlayer(void) { return g_local; }

int OwZonePlayer(int slot) {
  return g_ow_zones && g_live >= 0 && slot >= 0 && slot < OwZoneSlots() ? M.zone[g_live].slot_player[slot] : slot;
}

// SMW_OW_ZONES_STATS=1: once, how many bytes of a zone's blob each part of the state takes (the parts of RtlSaveRollbackState).
typedef struct Count { SaveLoadInfo base; size_t n; } Count;
static void CountFunc(SaveLoadInfo *sli, void *data, size_t size) { (void)data, ((Count *)sli)->n += size; }
static void PrintSizes(void) {
  Count c = { { &CountFunc }, 0 };
  Snes *snes = g_snes;
  size_t n[10], k = 0, total = 0;
#define PART(expr) do { c.n = 0; expr; n[k++] = c.n; total += c.n; } while (0)
  PART(cpu_saveload(snes->cpu, &c.base));
  PART(dma_saveload(snes->dma, &c.base));
  PART(ppu_saveload(snes->ppu, &c.base));
  PART(cart_saveload(snes->cart, &c.base));
  PART(c.base.func(&c.base, &snes->hPos, offsetof(Snes, openBus) + 1 - offsetof(Snes, hPos)); c.base.func(&c.base, snes->ram, 0x20000); c.base.func(&c.base, &snes->ramAdr, 4));
  PART(ppu_saveload(g_my_ppu, &c.base));
  PART(SmwAlternatingSaveLoad(&c.base));
  g_ow_zone_blob = true;
  PART(SmwSimultaneousSaveLoad(&c.base));
  PART(OwSaveLoad(&c.base));
  g_ow_zone_blob = false;
  printf("ow zones: blob parts (bytes): cpu %zu dma %zu snes ppu %zu cart %zu ram+snes %zu my ppu %zu alternating %zu coop %zu g_ow %zu; total %zu + 4 frame counter\n", n[0], n[1], n[2], n[3], n[4], n[5], n[6], n[7], n[8], total);
  fflush(stdout);
}

static double g_hash_ms;  // The last CoopGameplayHash of one zone.
static ByteArray g_prev[kMaxZones];  // Stats only: the zone's previous blob, to count how much a frame changes.
static double g_delta_bytes, g_delta_pages, g_delta_n;

static void SaveLive(int z) {
  if (g_delta && g_blob[z].size) {
    ByteArray_Resize(&g_prev[z], 0);
    ByteArray_AppendData(&g_prev[z], g_blob[z].data, g_blob[z].size);
  }
  double t = g_stats ? Now() : 0;
  g_ow_zone_blob = true;
  RtlSaveRollbackState(&g_blob[z]);
  g_ow_zone_blob = false;
  if (g_stats) {
    g_t_save += Now() - t, g_n_save++;
    g_blob_size = g_blob[z].size;
    if (g_delta && g_prev[z].size == g_blob[z].size) {
      for (size_t i = 0; i < g_blob[z].size; i++)
        g_delta_bytes += g_blob[z].data[i] != g_prev[z].data[i];
      for (size_t i = 0; i < g_blob[z].size; i += 4096)
        g_delta_pages += memcmp(g_blob[z].data + i, g_prev[z].data + i, g_blob[z].size - i < 4096 ? g_blob[z].size - i : 4096) != 0;
      g_delta_n++;
    }
    static bool printed;
    if (!printed)
      printed = true, PrintSizes();
  }
}

static void Enter(int z) {  // Makes zone z the game, from its blob.
  if (g_live == z)
    return;
  double t = g_stats ? Now() : 0;
  g_ow_zone_blob = true;
  RtlLoadRollbackState(&g_blob[z]);
  g_ow_zone_blob = false;
  g_live = z;
  if (g_stats)
    g_t_load += Now() - t, g_n_load++;
}

static int ZoneOf(int player) {
  for (int z = 0; z < kMaxZones; z++)
    for (int s = 0; M.zone[z].used && s < M.zone[z].nslots; s++)
      if (M.zone[z].slot_player[s] == player)
        return z;
  return -1;
}

static int ShownZone(void) {
  int z = ZoneOf(g_local);
  return z < 0 ? 0 : z;
}

static int ZoneCount(void) {
  int n = 0;
  for (int z = 0; z < kMaxZones; z++)
    n += M.zone[z].used;
  return n;
}

void OwZonesNoteEdit(int wx, int wy, uint8_t tile) {
  if (!g_ow_zones || g_applying || g_running < 0) return;
  OwStoreSet(&g_ow.edits, wx, wy, tile == OwGenTile(g_ow.seed, wx, wy) ? kOwNoEdit : tile);
}

static void ApplyJournal(int z) {
  OwWorldEdits *store = &g_ow.edits;
  uint32_t *cursor = &M.zone[z].cursor;
  g_applying = true;
  while (*cursor != store->head) {
    const OwJournalEntry *e = &store->journal[(*cursor)++ & (kOwJournalN - 1)];
    int x = e->x - g_ow.window_x0, y = e->y - g_ow.window_y0;
    if ((unsigned)x >= kOwWindowW || (unsigned)y >= kOwWindowH) {
      g_journal_skipped++;
      continue;
    }
    uint8_t tile = OwWorldTile(store, g_ow.seed, e->x, e->y);
    if (OwTileAt(e->x, y) != tile) {
      if (OwTileAt(e->x, y) == kMatCastleStone || tile == kMatCastleStone)
        OwSyncPuzzleTile(x, y, tile);
      else
        OwApplyTile(x, y, OwTileToMap16(tile));
    }
    g_journal_applied++;
  }
  g_applying = false;
}

// ---- Slots: a zone's players are its co-op slots 0..nslots-1; slot 0 is the native player.

static void SwapOwSlot(int a, int b) {
#define SW(f) do { \
  uint8_t tmp[sizeof(g_ow.f[a])]; \
  memcpy(tmp, &g_ow.f[a], sizeof(tmp)); \
  memcpy(&g_ow.f[a], &g_ow.f[b], sizeof(tmp)); \
  memcpy(&g_ow.f[b], tmp, sizeof(tmp)); \
} while (0)
  // Slot zero uses the native platform coordinates in an arena.
  if (g_ow.arena && !a)
    g_ow.tilt[0][0] = player_on_tilting_platform_xpos, g_ow.tilt[0][1] = player_on_tilting_platform_ypos;
  SW(tilt);
  if (g_ow.arena && !a)
    player_on_tilting_platform_xpos = g_ow.tilt[0][0], player_on_tilting_platform_ypos = g_ow.tilt[0][1];
  SW(inv); SW(hp); SW(coins); SW(dig_cooldown); SW(acts); SW(mine_x); SW(mine_y); SW(mine_left); SW(mine_total); SW(swing); SW(throws); SW(bombs);
#undef SW
}

static void SwapSlots(int z, int a, int b) {  // The zone is live.
  if (a == b)
    return;
  SmwCoopSwapSlots(a, b);
  SwapOwSlot(a, b);
  int8_t t = M.zone[z].slot_player[a];
  M.zone[z].slot_player[a] = M.zone[z].slot_player[b];
  M.zone[z].slot_player[b] = t;
}

static int WorldX(int slot) { return g_ow.window_x0 * 16 + (int16_t) * (uint16 *)SmwPlayerCtxByte(slot, &player_xpos); }
static int WorldY(int slot) { return g_ow.window_y0 * 16 + (int16_t) * (uint16 *)SmwPlayerCtxByte(slot, &player_ypos); }

static bool CoopRunning(int z) {  // Every slot of the zone is in the room (extra players are made on the first in-level frame).
  for (int s = 1; s < M.zone[z].nslots; s++)
    if (!SmwCoopSlotActive(s))
      return false;
  return misc_game_mode == 0x14;
}

static void NotePositions(int z);

static void Split(int z, int s, int nz) {  // Zone z is live; its slot s goes to the new zone nz (index nz > z or not: order is by index).
  if (getenv("SMW_OW_LOG") || g_stats)
    printf("ow zones: frame %u SPLIT zone %d slot %d (player %d) -> new zone %d; world x %d vs %d, y %d vs %d, window x0 %d y0 %d\n", M.frame, z, s, M.zone[z].slot_player[s], nz,
           WorldX(s), WorldX(0), WorldY(s), WorldY(0), g_ow.window_x0, g_ow.window_y0), fflush(stdout);
  g_splits++;
  SaveLive(z);  // The copy: same blob, then each side removes the other's players.
  ByteArray_Resize(&g_blob[nz], 0);
  ByteArray_AppendData(&g_blob[nz], g_blob[z].data, g_blob[z].size);
  M.zone[nz] = M.zone[z];
  // The old zone loses slot s: the last slot takes its place, then the last slot is deactivated.
  int last = M.zone[z].nslots - 1;
  SwapSlots(z, s, last);
  SmwCoopDeactivateSlot(last);
  M.zone[z].nslots--;
  NotePositions(z);
  SaveLive(z);
  // The new zone keeps slot s as its first player and loses the rest.
  Enter(nz);
  SwapSlots(nz, 0, s);
  for (int p = 1; p < M.zone[nz].nslots; p++)
    SmwCoopDeactivateSlot(p);
  M.zone[nz].nslots = 1;
  M.zone[nz].used = 1;
  SmwAlternatingApplyGfx();
  NotePositions(nz);
  SaveLive(nz);
}

// A player between two zones, or out of the world (ticket 248): what a zone holds of them, in world coordinates.
typedef struct Carried {
  uint8_t img[0x2000];
  int32_t wx, wy, x0, y0;
  uint16_t tilt[2];
  OwInv inv;
  OwHp hp;
  OwActs acts;
  OwSwing swing;
  OwThrows throws;
  OwBombRack bombs;
  uint32_t coins;
  int32_t cooldown, mx, my, left, total;
} Carried;
static Carried g_parked[kOwPlayers];  // Those who are not here; part of a snapshot.

static void TakeOut(int z, int i, Carried *c) {  // A copy: the slot stays.
  const ZoneMeta *src = &M.zone[z];
  Enter(z);
  SmwPlayerCtxStore(0);
  memset(c, 0, sizeof(*c));
  SmwPlayerCtxGet(i, c->img);
  c->wx = src->wx[i], c->wy = src->wy[i], c->x0 = src->x0, c->y0 = src->y0;
  memcpy(c->tilt, g_ow.tilt[i], sizeof(c->tilt));
  memcpy(&c->inv, &g_ow.inv[i], sizeof(c->inv));
  memcpy(&c->hp, &g_ow.hp[i], sizeof(c->hp));
  memcpy(&c->acts, &g_ow.acts[i], sizeof(c->acts));
  memcpy(&c->swing, &g_ow.swing[i], sizeof(c->swing));
  memcpy(&c->throws, &g_ow.throws[i], sizeof(c->throws));
  memcpy(&c->bombs, &g_ow.bombs[i], sizeof(c->bombs));
  c->throws.boomerang.hits &= kOwThrowMeant;  // Sprite slots belong to the zone.
  c->coins = g_ow.coins[i];
  c->cooldown = g_ow.dig_cooldown[i], c->mx = g_ow.mine_x[i], c->my = g_ow.mine_y[i] + src->y0;
  c->left = g_ow.mine_left[i], c->total = g_ow.mine_total[i];
}

static void PutAt(int s, int x, int y) {  // Pixels in the loaded zone's window.
  *(uint16 *)SmwPlayerCtxByte(s, &player_xpos) = *(uint16 *)SmwPlayerCtxByte(s, &player_current_xpos) = x;
  *(uint16 *)SmwPlayerCtxByte(s, &player_ypos) = *(uint16 *)SmwPlayerCtxByte(s, &player_current_ypos) = y;
}

static int PutIn(int a, int player, const Carried *c) {  // The new slot. Zone a stays loaded.
  ZoneMeta *dst = &M.zone[a];
  Enter(a);
  int s = dst->nslots++;
  dst->slot_player[s] = player;
  SmwCoopActivateSlot(s);
  SmwPlayerCtxPut(s, c->img);
  PutAt(s, c->wx - dst->x0 * 16, c->wy - dst->y0 * 16);
  *SmwPlayerCtxByte(s, &sprites_yoshi_slot_index) = *SmwPlayerCtxByte(s, &yoshi_stray_yoshi_flag) = 0;  // His Yoshi's sprite stayed behind.
  int my = c->my - dst->y0;
  memcpy(g_ow.tilt[s], c->tilt, sizeof(c->tilt));
  g_ow.coins[s] = c->coins;
  g_ow.inv[s] = c->inv, g_ow.hp[s] = c->hp;
  g_ow.dig_cooldown[s] = c->cooldown, g_ow.acts[s] = c->acts;
  g_ow.mine_x[s] = c->mx, g_ow.mine_y[s] = my;
  g_ow.mine_left[s] = (unsigned)my < kOwWindowH ? c->left : 0;
  g_ow.swing[s] = c->swing;
  g_ow.throws[s] = c->throws;
  g_ow.bombs[s] = c->bombs;
  g_ow.mine_total[s] = c->total;
  return s;
}

static void Merge(int a, int b) {
  // Keep the target camera and sprites. Move all player images through world coordinates.
  ZoneMeta *src = &M.zone[b];
  if (getenv("SMW_OW_LOG") || g_stats)
    printf("ow zones: frame %u MERGE zone %d (%d players) into zone %d\n", M.frame, b, src->nslots, a), fflush(stdout);
  g_merges++;
  for (int i = 0; i < src->nslots; i++) {
    static Carried c;
    TakeOut(b, i, &c);
    PutIn(a, src->slot_player[i], &c);
    SaveLive(a);
  }
  memset(src, 0, sizeof(*src));
}

static bool Fits(const ZoneMeta *a, const ZoneMeta *b) {
  for (int i = 0; i < a->nslots; i++) {
    int col = (a->wx[i] >> 4) - b->x0, row = (a->wy[i] >> 4) - b->y0;
    if (col < 16 || col >= kOwWindowW - 16 || row < 2 || row >= kOwWindowH - 2) return false;
    for (int j = 0; j < b->nslots; j++)
      if (llabs((int64_t)a->wx[i] - b->wx[j]) >= kMergeDx || abs(a->wy[i] - b->wy[j]) >= kMergeDy) return false;
  }
  return true;
}

static void NotePositions(int z) {  // Zone z is live, after its frame.
  M.zone[z].x0 = g_ow.window_x0, M.zone[z].y0 = g_ow.window_y0;
  M.zone[z].arena = g_ow.arena;
  M.zone[z].coop_ok = CoopRunning(z) && !g_ow.arena;  // A boss room keeps its players however far apart they are.
  for (int s = M.zone[z].nslots; s < kOwPlayers; s++) {
    M.zone[z].slot_player[s] = -1;
    M.zone[z].wx[s] = M.zone[z].wy[s] = 0;
  }
  for (int s = 0; s < M.zone[z].nslots; s++)
    M.zone[z].wx[s] = WorldX(s), M.zone[z].wy[s] = WorldY(s);
  static int trace = -1;
  if (trace < 0)
    trace = getenv("SMW_OW_ZONES_TRACE") ? atoi(getenv("SMW_OW_ZONES_TRACE")) : 0;
  if (trace && M.frame % trace == 0 && g_running == z)
    printf("ow zones trace: frame %u zone %d x0 %d y0 %d %d players from %d, world x %d y %d (col %d row %d)\n", M.frame, z, g_ow.window_x0, g_ow.window_y0, M.zone[z].nslots, M.zone[z].slot_player[0],
           M.zone[z].wx[0], M.zone[z].wy[0], M.zone[z].wx[0] >> 4, M.zone[z].wy[0] >> 4), fflush(stdout);
}

// Between frames, fixed order: splits first (zone index order), then merges (pairs in index order).
static void Topology(void) {
  for (int z = 0; z < kMaxZones; z++) {
    if (!M.zone[z].used || M.zone[z].nslots < 2 || !M.zone[z].coop_ok)
      continue;
    for (int s = 1; s < M.zone[z].nslots; s++) {
      int nz = -1;
      bool fits = true;
      for (int i = 0; i < s; i++)
        if (llabs((int64_t)M.zone[z].wx[s] - M.zone[z].wx[i]) > kSplitDx ||
            abs(M.zone[z].wy[s] - M.zone[z].wy[i]) > kSplitDy)
          fits = false;
      if (fits) continue;
      for (int k = 0; k < kMaxZones && nz < 0; k++)
        nz = M.zone[k].used ? -1 : k;
      if (nz < 0)
        break;
      Enter(z);
      Split(z, s, nz);
      break;  // One split per zone per frame.
    }
  }
  for (int a = 0; a < kMaxZones; a++)
    for (int b = a + 1; b < kMaxZones; b++) {
      const ZoneMeta *za = &M.zone[a], *zb = &M.zone[b];
      if (!za->used || !zb->used || !za->coop_ok || !zb->coop_ok || !za->nslots || !zb->nslots ||
          za->nslots + zb->nslots > kOwPlayers || !Fits(za, zb) || !Fits(zb, za))
        continue;
      Merge(a, b);
      NotePositions(a);
    }
}

// One batch at a time. Only the worker touches jobs between request and ready.
// The game never waits for a miss: normal synchronous generation still works.
typedef struct TerrainJob {
  int cx, cy;
  uint8_t tiles[kOwChunk][kOwChunk];
} TerrainJob;

static struct {
  SDL_Thread *thread;
  SDL_sem *request, *ready;
  SDL_atomic_t stop;
  bool busy, disabled, verify;
  uint64_t seed;
  int rules, count;
  uint16_t place[kFortMax];
  TerrainJob jobs[8];
} terrain;

static int SDLCALL GenerateTerrain(void *unused) {
  (void)unused;
  OwGeneratorSetRules(terrain.rules);
  OwFortSetPlaces(terrain.place);
  while (SDL_SemWait(terrain.request) == 0 && !SDL_AtomicGet(&terrain.stop)) {
    for (int i = 0; i < terrain.count; i++) {
      if (SDL_AtomicGet(&terrain.stop)) return 0;
      TerrainJob *j = &terrain.jobs[i];
      OwWorldChunk(terrain.seed, j->cx, j->cy, j->tiles);
    }
    SDL_SemPost(terrain.ready);
  }
  return 0;
}

void OwZonesStopTerrain(void) {
  if (terrain.thread) {
    SDL_AtomicSet(&terrain.stop, 1);
    SDL_SemPost(terrain.request);
    SDL_WaitThread(terrain.thread, NULL);
  }
  if (terrain.request) SDL_DestroySemaphore(terrain.request);
  if (terrain.ready) SDL_DestroySemaphore(terrain.ready);
  memset(&terrain, 0, sizeof(terrain));
}

static void PrefetchTerrain(void) {
  if (terrain.disabled || !g_ow.booted || !M.restored) return;
  if (terrain.thread && (terrain.seed != g_ow.seed || terrain.rules != g_ow.rules ||
                         memcmp(terrain.place, g_ow.forts.place, sizeof(terrain.place))))
    OwZonesStopTerrain();
  if (!terrain.thread) {
    const char *opt = getenv("SMW_OW_PREFETCH");
    if (opt && !atoi(opt)) {
      terrain.disabled = true;
      return;
    }
    terrain.verify = opt && atoi(opt) == 2;
    terrain.seed = g_ow.seed;
    terrain.rules = g_ow.rules;
    memcpy(terrain.place, g_ow.forts.place, sizeof(terrain.place));
    terrain.request = SDL_CreateSemaphore(0);
    terrain.ready = SDL_CreateSemaphore(0);
    if (terrain.request && terrain.ready)
      terrain.thread = SDL_CreateThread(GenerateTerrain, "terrain", NULL);
    if (!terrain.thread) {
      fprintf(stderr, "Terrain prefetch unavailable: %s\n", SDL_GetError());
      OwZonesStopTerrain();
      terrain.disabled = true;
      return;
    }
  }
  if (terrain.busy) {
    if (SDL_SemTryWait(terrain.ready) != 0) return;
    terrain.busy = false;
    for (int i = 0; i < terrain.count; i++) {
      TerrainJob *j = &terrain.jobs[i];
      if (terrain.verify) {
        uint8_t ref[kOwChunk][kOwChunk];
        OwWorldChunk(terrain.seed, j->cx, j->cy, ref);
        if (memcmp(ref, j->tiles, sizeof(ref))) {
          fprintf(stderr, "Terrain mismatch at %d,%d\n", j->cx, j->cy);
          OwZonesStopTerrain();
          terrain.disabled = true;
          return;
        }
      }
      OwCacheChunk(terrain.seed, j->cx, j->cy, j->tiles);
      if (g_ow_stats.enabled) g_ow_stats.prefetched++;
    }
  }
  terrain.count = 0;
  for (int z = 0; z < kMaxZones; z++) {
    const ZoneMeta *m = &M.zone[z];
    if (!m->used || !m->nslots || !m->coop_ok || m->arena) continue;
    int right = m->x0 + kOwWindowW - 1 + kOwRebaseCols;
    int bottom = m->y0 + kOwWindowH + kOwRebaseRows;
    for (int cy = (m->y0 - kOwRebaseRows - 1) >> 5; cy <= bottom >> 5; cy++) {
      if ((unsigned)cy >= kOwWorldRows / kOwChunk) continue;
      for (int cx = (m->x0 - kOwRebaseCols) >> 5; cx <= right >> 5; cx++) {
        if (OwChunkCached(terrain.seed, cx, cy)) continue;
        int i = 0;
        while (i < terrain.count && (terrain.jobs[i].cx != cx || terrain.jobs[i].cy != cy)) i++;
        if (i < terrain.count) continue;
        terrain.jobs[i].cx = cx;
        terrain.jobs[i].cy = cy;
        if (++terrain.count == (int)(sizeof(terrain.jobs) / sizeof(terrain.jobs[0]))) goto submit;
      }
    }
  }
submit:
  if (terrain.count) {
    terrain.busy = true;
    SDL_SemPost(terrain.request);
  }
}

void OwZonesReset(void) {
  OwZonesStopTerrain();
  memset(&g_ow_stats, 0, sizeof(g_ow_stats));
  memset(&M, 0, sizeof(M));
  g_live = g_running = -1;
  g_ow_zones = false;
  for (int i = 0; i < kMaxZones; i++)
    g_blob[i].size = 0;
  memset(g_parked, 0, sizeof(g_parked));
}

bool OwZonesReady(void) { return M.restored; }

int OwZoneLives(int slot) { return M.lives[OwZonePlayer(slot)]; }

void OwZoneChangeLives(int slot, int delta) {
  int p = OwZonePlayer(slot), n = M.lives[p] + delta;
  M.lives[p] = n < 0 ? 0 : n > 99 ? 99 : n;
}

void OwZonesExport(OwSaveData *d) {
  int live = g_live;
  const OwSaveData *old = OwSavedPlayers();
  if (old) {
    memcpy(d->player, old->player, sizeof(d->player));
    // A returning player may have missed a session in which zone indices
    // were reused. Give absent players independent groups until they return.
    for (int p = 0; p < kOwPlayers; p++)
      if (d->player[p].zone) d->player[p].zone = p + 1;
    memcpy(d->inv, old->inv, sizeof(d->inv));
    memcpy(d->hp, old->hp, sizeof(d->hp));
    memcpy(d->hp_max, old->hp_max, sizeof(d->hp_max));
  }
  for (int z = 0; z < kMaxZones; z++) {
    ZoneMeta *m = &M.zone[z];
    if (!m->used) continue;
    Enter(z);
    for (int s = 0; s < m->nslots; s++) {
      int p = m->slot_player[s], x = m->wx[s] - m->x0 * 16, y = m->wy[s] - m->y0 * 16;
      int32_t x0 = m->x0;
      uint16_t y0 = m->y0;
      if (g_ow.arena) OwArenaHome(&x0, &y0, &x, &y);  // A fight is never saved: its players are at the lantern.
      d->player[p] = (OwPlayerRecord){ m->slot_player[0] + 1, M.lives[p], g_ow.story.keys[p], x0, y0, x, y, g_ow.coins[s] };
      d->inv[p] = g_ow.inv[s];
      d->hp[p] = g_ow.hp[s].hp;
      d->hp_max[p] = OwHpMax(&g_ow.hp[s]);
    }
  }
  for (int p = 0; p < kOwPlayers; p++) {  // Ticket 248: whoever left keeps their things and their place.
    if (!M.restored || M.here >> p & 1 || p >= (g_simultaneous_coop ? g_simultaneous_players : 1)) continue;
    const Carried *c = &g_parked[p];
    d->player[p] = (OwPlayerRecord){ !p || (M.seen >> p & 1) ? p + 1 : 0, M.lives[p], g_ow.story.keys[p], c->x0, c->y0, c->wx - c->x0 * 16, c->wy - c->y0 * 16, c->coins };
    d->inv[p] = c->inv;
    d->hp[p] = c->hp.hp;
    d->hp_max[p] = OwHpMax(&c->hp);
  }
  Enter(live);
  d->window_x0 = d->player[0].x0, d->window_y0 = d->player[0].y0;
  d->xpos = d->player[0].x, d->ypos = d->player[0].y;
}

// The loaded zone's window and camera, for a player at (x, y) in it.
static void MoveWindow(int32_t x0, int y0, int x, int y) {
  g_ow.window_y0 = y0;
  OwLoadWindow(x0);
  mirror_current_layer1_xpos = misc_layer1_pos[0].x = x > 128 ? x - 128 : 0;
  mirror_current_layer1_ypos = misc_layer1_pos[0].y = y > 112 ? y - 112 : 0;
  InitializeLevelLayer1And2Tilemaps();
}

// Wait for the engine to create the extra contexts. Rebuild saved groups from
// the common boot image, before normal distance-based splits and merges.
static void RestorePlayers(void) {
  if (M.restored || !M.zone[0].coop_ok) return;
  M.restored = 1;
  const OwSaveData *d = OwSavedPlayers();
  for (int p = 0; d && p < kOwPlayers; p++)
    M.seen |= (d->player[p].zone != 0) << p;
  if (!d || !d->player[0].zone) return;
  int count = M.zone[0].nslots;
  for (int p = count - 1; p > 0; p--) {
    int z = d->player[p].zone;
    if (z && z != d->player[0].zone) {
      Enter(0);
      Split(0, p, p);
    }
  }
  for (int z = 0; z < count; z++) {
    ZoneMeta *m = &M.zone[z];
    if (!m->used) continue;
    Enter(z);
    const OwPlayerRecord *first = &d->player[m->slot_player[0]];
    if (z) MoveWindow(first->x0, first->y0, first->x, first->y);
    for (int i = 0; i < m->nslots; i++) {
      int p = m->slot_player[i];
      const OwPlayerRecord *r = &d->player[p];
      if (!r->zone) continue;
      M.lives[p] = r->lives;
      PutAt(i, r->x + (r->x0 - g_ow.window_x0) * 16, r->y + (r->y0 - g_ow.window_y0) * 16);
    }
    NotePositions(z);
    SaveLive(z);
  }
  for (int a = 1; a < count; a++)
    for (int b = a + 1; b < count; b++)
      if (M.zone[a].used && M.zone[b].used && d->player[a].zone == d->player[b].zone) {
        Merge(a, b);
        NotePositions(a);
      }
}

// ---- One round.

static uint16_t PadOf(const Round *r, int player) {
  return player < 0 ? 0 : player < 2 ? (r->inputs >> (12 * player)) & 0xfff : r->extra[player - 2] & 0xfff;
}

static void ForceZones(void);

static void Initialize(void) {
  if (M.started) return;
  M.started = 1;
  M.frame = snes_frame_counter;
  M.clock = g_ow.clock;
  M.zone[0].used = 1;
  M.zone[0].nslots = g_simultaneous_coop ? g_simultaneous_players : 1;
  M.head = M.zone[0].cursor = OwStoreHead(&g_ow.edits);
  for (int p = 0; p < kOwPlayers; p++) {
    M.zone[0].slot_player[p] = p < M.zone[0].nslots ? p : -1;
    M.lives[p] = 5;
  }
  M.here = (1u << M.zone[0].nslots) - 1;
  g_live = 0;
  SaveLive(0);
}

// Scratch for this round only. Finish all transfers before the next snapshot.
// A distant respawn must not drag the other slots into its new window.
static unsigned home_mask;
static bool rested;  // A sleep can advance the shared clock in any zone.
void OwZonesRested(void) { rested = true; }
void OwZoneReturnHome(int player) {
  home_mask |= 1u << player;
}

// Loads the player's zone, after moving anyone who is not in `with` out of it. The zone.
static int Alone(int player, unsigned with) {
  int z = ZoneOf(player), s = 0;
  unsigned others = 0;
  for (int i = 0; i < M.zone[z].nslots; i++) {
    others |= 1u << M.zone[z].slot_player[i];
    if (M.zone[z].slot_player[i] == player) s = i;
  }
  Enter(z);
  if (!(others & ~with)) return z;
  int nz = 0;  // As many zones as players, so a shared zone guarantees a free one.
  while (M.zone[nz].used) nz++;
  Split(z, s, nz);
  return nz;
}

static void ReturnHome(int player) {
  if (ZoneOf(player) < 0) return;
  int z = Alone(player, 1u << player);
  OwReturnHome(player);
  NotePositions(z);
  SaveLive(z);
}

// Ticket 084b: whoever is in a fight in a boss room is in that fight's arena zone, and nobody else is. So a death, a win,
// a wipe, leaving and a disconnect are all the same way out: the fight's player mask. The others in the room play on.
static void Arenas(void) {
  for (int i = 0; i < kOwBossSlots; i++) {
    const OwBoss *b = &g_ow.bosses[i];
    if (!OwBossFighting(b) || !kOwBossDefs[b->kind].level) continue;
    unsigned go = 0;
    for (int p = 0; p < kOwPlayers; p++) {
      int z = ZoneOf(p);
      if ((OwBossAlive(b) >> p & 1) && z >= 0 && !M.zone[z].arena) go |= 1u << p;
    }
    if (!go) continue;
    int a = -1;
    for (int p = 0; p < kOwPlayers; p++) {
      if (!(go >> p & 1)) continue;
      int z = Alone(p, go);
      if (a >= 0 && z != a) {
        Merge(z < a ? z : a, z < a ? a : z);  // The primary zone always stays.
        z = z < a ? z : a;
      }
      a = z;
    }
    Enter(a);
    OwArenaEnter(i, a);
    NotePositions(a);
    SaveLive(a);
    if (getenv("SMW_OW_LOG"))
      printf("ow arena f%u players %x enter, zone %d\n", M.clock, go, a), fflush(stdout);
  }
  for (int p = 0; p < kOwPlayers; p++) {
    int z = ZoneOf(p);
    if (z < 0 || !M.zone[z].arena) continue;
    const OwBoss *b = &g_ow.bosses[M.zone[z].arena - 1];
    if (OwBossFighting(b) && (OwBossAlive(b) >> p & 1)) continue;
    Enter(z);
    if (!CoopRunning(z)) continue;  // Still loading: next time.
    z = Alone(p, 1u << p);
    OwWellMenu *home = &g_ow.well_menu[p];  // Ticket 274: sent home out of the fight, not to its lantern.
    if (home->pending) g_ow.arena_x = home->target, g_ow.arena_floor = home->target_y, *home = (OwWellMenu){0};
    OwArenaLeave();
    NotePositions(z);
    SaveLive(z);
    if (getenv("SMW_OW_LOG"))
      printf("ow arena f%u p%d back at the lantern, zone %d\n", M.clock, p, z), fflush(stdout);
  }
}

// ---- Coming and going (ticket 248). A world open to others boots with everybody in it, and whoever isn't there is then taken
// out: what a zone holds of them waits in g_parked, part of the shared state.

// False: not yet, this zone is between two rooms.
static bool Park(int p) {
  int z = ZoneOf(p), s = 0;
  if (z < 0) return true;
  Enter(z);
  if (!M.zone[z].arena && !CoopRunning(z)) return false;
  int bx, by;
  bool lantern = OwBossSavedPlace(p, &bx, &by);  // World fights have no arena exit.
  for (int i = 0; i < kOwBossSlots; i++)
    g_ow.bosses[i].players &= ~(1u << p);
  if (M.zone[z].arena) return false;  // Arenas() brings them out first.
  while (M.zone[z].slot_player[s] != p) s++;
  OwYoshiLeave(s);
  NotePositions(z);
  g_ow.sleeping[p] = 0;
  g_ow.forts.man[p].alive = 0;
  memset(&g_ow.chests.menu[p], 0, sizeof(g_ow.chests.menu[p]));
  TakeOut(z, s, &g_parked[p]);
  if (lantern) g_parked[p].wx = bx, g_parked[p].wy = by;
  int last = M.zone[z].nslots - 1;
  if (last) {
    SwapSlots(z, s, last);
    SmwCoopDeactivateSlot(last);
    M.zone[z].nslots--;
    if (!s) SmwAlternatingApplyGfx();
    NotePositions(z);
    SaveLive(z);
    return true;
  }
  memset(&M.zone[z], 0, sizeof(M.zone[z]));
  g_live = -1;
  if (z) return true;
  int b = 0;  // The primary zone always stays: another one becomes it.
  for (int k = kMaxZones - 1; k > 0; k--)
    if (M.zone[k].used && (!b || !M.zone[k].arena || M.zone[b].arena)) b = k;
  ByteArray t = g_blob[0];
  g_blob[0] = g_blob[b], g_blob[b] = t;
  M.zone[0] = M.zone[b];
  memset(&M.zone[b], 0, sizeof(M.zone[b]));
  return true;
}

// Back to where they left, or, the first time, beside the first player who is here. False: nobody can take them in yet.
static bool Unpark(int p) {
  int a = -1;
  for (int q = 0; q < kOwPlayers; q++) {
    int z = ZoneOf(q);
    if (z < 0 || (a >= 0 && (M.zone[z].arena || !M.zone[a].arena))) continue;
    Enter(z);
    if (CoopRunning(z)) a = z;
  }
  if (a < 0) return false;
  Carried *c = &g_parked[p];
  int s = PutIn(a, p, c);
  if (M.seen >> p & 1) {
    int nz = 0;  // As many zones as players: one is free.
    while (M.zone[nz].used) nz++;
    NotePositions(a);
    Split(a, s, nz);
    if (g_ow.arena) OwArenaLeave();  // Restore the world level in the copy only.
    for (int k = 0; k < 12; k++) spr_current_status[k] = g_ow.spr_hp[k] = 0;  // The other zone's.
    MoveWindow(c->x0, c->y0, c->wx - c->x0 * 16, c->wy - c->y0 * 16);
    PutAt(0, c->wx - c->x0 * 16, c->wy - c->y0 * 16);
    a = nz, s = 0;
  } else {
    PutAt(s, M.zone[a].wx[0] - M.zone[a].x0 * 16, M.zone[a].wy[0] - M.zone[a].y0 * 16);
  }
  *SmwPlayerCtxByte(s, &timer_player_hurt) = 127;
  memset(c, 0, sizeof(*c));
  NotePositions(a);
  SaveLive(a);
  return true;
}

// Run only as a frame-stamped order. Even when the server is empty the last
// player can still be live, keeping a runnable zone for the next arrival.
void OwZoneFreePlayer(int p) {
  Carried *c = &g_parked[p];
  memset(c, 0, sizeof(*c));
  OwHpFill(&c->hp);
  for (int i = 0; i < kOwRecipeCount; i++)
    if (kOwRecipes[i].out == kOwBench) c->inv.rcursor = i;
  int x = g_ow.spawn_x;
  c->x0 = (x & ~(kOwRebaseCols - 1)) - kOwRebaseCols;
  c->y0 = OwStartY0(g_ow.seed, x);
  c->wx = x * 16;
  c->wy = OwSurface2(g_ow.seed, x) * 16 - 32;
  M.seen &= ~(1u << p);
  M.lives[p] = 5;
  if (ZoneOf(p) >= 0) {
    int z = Alone(p, 1u << p);
    OwYoshiLeave(0);
    if (g_ow.arena) OwArenaLeave();
    SmwPlayerCtxPut(0, c->img);
    SmwPlayerCtxLoad(0);
    g_ow.inv[0] = c->inv;
    g_ow.hp[0] = c->hp;
    g_ow.coins[0] = g_ow.dig_cooldown[0] = g_ow.mine_left[0] = g_ow.mine_total[0] = 0;
    g_ow.mine_x[0] = g_ow.mine_y[0] = 0;
    g_ow.acts[0] = (OwActs){0};
    g_ow.swing[0] = (OwSwing){0};
    g_ow.throws[0] = (OwThrows){0};
    g_ow.bombs[0] = (OwBombRack){0};
    MoveWindow(c->x0, c->y0, c->wx - c->x0 * 16, c->wy - c->y0 * 16);
    PutAt(0, c->wx - c->x0 * 16, c->wy - c->y0 * 16);
    NotePositions(z);
    SaveLive(z);
  }
  // Boss keys belong to the world. Every record must match story.beaten.
  g_ow.story.rewards[p] = g_ow.story.light_day[p] = g_ow.story.home_at[p] = 0;
  g_ow.claims.left[p] = g_ow.claims.house[p] = 0;
  g_ow.beds.x[p] = g_ow.beds.y[p] = g_ow.beds.valid[p] = 0;
  g_ow.lesson[p] = g_ow.sleeping[p] = g_ow.look[p] = g_ow.extra[p] = g_ow.emote[p] = 0;
  g_ow.map.explored.pin_x[p] = g_ow.map.explored.pin_y[p] = 0;
  g_ow.forts.key[p] = g_ow.forts.rode[p] = 0;
  for (int i = 0; i < kFortMax; i++) g_ow.forts.save[i].chests[p] = 0;
  for (int i = 0; i < kOwBossSlots; i++) {
    OwBoss *b = &g_ow.bosses[i];
    b->players &= ~(1u << p);
    b->dead &= ~(1u << p);
    b->spoils &= ~(1u << p);
    b->away[p] = b->hit_wait[p] = b->open_hits[p] = b->calm[p] = b->quit[p] = 0;
  }
  for (int i = 0; i < kYoshiMax; i++)
    if (g_ow.yoshis.rec[i].owner == p) g_ow.yoshis.rec[i] = (OwYoshi){0};
  for (int i = 0; i < kOwTalkSites; i++) g_ow.dialogue.purse[i].spent[p] = 0;
  for (int i = 0; i < kFolkMax; i++) {
    OwFolk *f = &g_ow.folks.rec[i];
    f->points[p] = f->did[p] = f->tier[p] = 0;
    f->grudge &= ~(1u << p);
  }
  for (int i = 0; i < kStandingMax; i++) {
    OwStanding *v = &g_ow.folks.village[i];
    v->warned[p] = v->since[p] = v->debt[p] = 0;
  }
#define CLEAR_PLAYER(field) memset(&g_ow.field[p], 0, sizeof(g_ow.field[p]))
  CLEAR_PLAYER(forts.man);
  CLEAR_PLAYER(forts.warp);
  CLEAR_PLAYER(forts.slip);
  CLEAR_PLAYER(map.cursor);
  CLEAR_PLAYER(well_menu);
  CLEAR_PLAYER(quests.e);
  CLEAR_PLAYER(plans.slot);
  CLEAR_PLAYER(plans.hand);
  CLEAR_PLAYER(yoshis.note);
  CLEAR_PLAYER(dialogue.player);
  CLEAR_PLAYER(farm.meals);
  CLEAR_PLAYER(chests.menu);
  CLEAR_PLAYER(caps);
  CLEAR_PLAYER(jars);
#undef CLEAR_PLAYER
}

static void Seats(unsigned here) {
  if (!M.restored) return;
  for (int p = 0; p < kOwPlayers; p++) {
    bool on = here >> p & 1;
    // Unpark a replacement before removing the last runnable slot.
    if (!on && M.here == (1u << p)) continue;
    if (on == (M.here >> p & 1) || !(on ? Unpark(p) : Park(p))) continue;
    M.here ^= 1u << p;
    if (getenv("SMW_OW_LOG"))
      printf("ow zones: frame %u player %d %s\n", M.frame, p, on ? "is here" : "left"), fflush(stdout);
  }
  // Count each arrival even while another departure is deferred. Ignore
  // boot slots that have yet to be parked and were never requested.
  M.seen |= M.here & here;
}

// Ticket 276. Players in a zone are the ones in the world; a dead one was woken by OwRespawn.
bool OwZonesAsleep(int *asleep, int *total) {
  *asleep = *total = 0;
  for (int p = 0; p < kOwPlayers; p++)
    if (ZoneOf(p) >= 0) ++*total, *asleep += g_ow.sleeping[p] != 0;
  return *asleep > 0;
}

// The night passes once all of them lie in a bed, wherever they are. One fixed point of the round, after every coming
// and going, from state in the snapshot and the hash, so a rollback replay decides the same.
static void SleepStep(void) {
  int asleep, total;
  if (!OwZonesAsleep(&asleep, &total) || asleep < total) return;
  for (int z = 0; z < kMaxZones; z++) {
    if (!M.zone[z].used) continue;
    Enter(z);
    for (int s = 0; s < M.zone[z].nslots; s++) {
      OwHpFill(g_ow.hp + s);
      g_ow.sleeping[M.zone[z].slot_player[s]] = 0;
    }
    io_sound_ch3 = 0x29;  // Good morning.
    SaveLive(z);
  }
  if (getenv("SMW_OW_LOG"))
    printf("ow sleep f%u all %d asleep\n", M.frame, total), fflush(stdout);
  M.clock = OwRest(M.clock, NULL, 0);
}

static void RunRound(const Round *r, bool replay, bool local) {
  home_mask = 0;
  bool timing = g_stats || g_ow_stats.enabled;
  double replay_start = replay ? OwProfileTime() : 0;
  double t0 = g_stats ? Now() : 0;
  Initialize();
  if (g_order) {  // Ticket 260: what is for the whole world, before anyone moves. The rest waits for its player's turn.
    g_ow.clock = M.clock;
    OwOrderBegin(g_order);
    M.clock = g_ow.clock;
  }
  // With no connected players, retain the last runnable zone for the next
  // arrival. Advance network time without moving any offline players.
  if (!local && M.restored && !r->here) {
    snes_frame_counter = ++M.frame;
    return;
  }
  int shown = ShownZone();
  // Use the same membership for all draws. Transfers at the end of this
  // round first appear in the next round's pictures.
  int panes = 0;
  if (local && g_simultaneous_coop && g_simultaneous_players > 1 && g_simultaneous_players <= 4 &&
      (g_split < 0 ? M.zone[shown].nslots < g_simultaneous_players : g_split))
    panes = g_simultaneous_players;
  uint32_t next_clock = M.clock;
  for (int z = 0; z < kMaxZones; z++) {
    if (!M.zone[z].used)
      continue;
    Enter(z);
    g_running = z;
    snes_frame_counter = M.frame;
    g_ow.clock = M.clock;
    rested = false;
    ApplyJournal(z);
    uint32_t pads[kOwPlayers];
    for (int s = 0; s < kOwPlayers; s++)
      pads[s] = s < M.zone[z].nslots ? PadOf(r, M.zone[z].slot_player[s]) : 0;
    bool show = z == shown && !replay;
    RtlCoopInput in = { .controllers = (r->inputs & 0xC0000000u) | pads[0] | pads[1] << 12, .apu_port2 = r->apu, .rollback = !show };
    for (int s = 2; s < kOwPlayers; s++) in.extra[s - 2] = pads[s];
    for (int s = 0; s < M.zone[z].nslots; s++)
      in.ow[s] = r->ow[M.zone[z].slot_player[s]];
    double t1 = timing ? Now() : 0;
    RtlRunCoopFrame(&in, true);
    double t2 = timing ? Now() : 0;
    // Only the shown zone feeds the APU, even when every zone is visible.
    g_ow_hidden_draw = !show && !(panes && M.zone[z].nslots);
    g_ppu_skip_draw = g_ow_hidden_draw && g_skipdraw;
    g_hooks->draw(panes);
    g_ppu_skip_draw = false;
    g_ow_hidden_draw = false;
    if (show && !panes)
      g_hooks->capture();
    double t3 = timing ? Now() : 0;
    if (g_ow_stats.enabled) {
      g_ow_stats.run += t2 - t1;
      g_ow_stats.draw += t3 - t2;
    }
    M.zone[z].cursor = OwStoreHead(&g_ow.edits);
    if (!z || rested) next_clock = g_ow.clock;  // Zone zero also restores time during boot.
    double t4 = g_stats ? Now() : 0;
    NotePositions(z);
    SaveLive(z);
    g_running = -1;
    if (g_stats)
      g_t_run += t2 - t1, g_t_draw += t3 - t2, g_t_flush += t4 - t3;
  }
  M.frame++;
  g_ow.clock = M.clock = next_clock;  // Shared across transfers, even when zone zero leaves.
  M.head = OwStoreHead(&g_ow.edits);
  double t5 = timing ? Now() : 0;
  RestorePlayers();
  if (r->here) Seats(r->here);
  ForceZones();
  for (int p = 0; p < kOwPlayers; p++)
    if (home_mask & (1u << p)) ReturnHome(p);
  Arenas();
  Topology();
  SleepStep();
  if (g_ow_stats.enabled) {
    g_ow_stats.topology += Now() - t5;
    g_ow_stats.zones = ZoneCount();
    if (replay) g_ow_stats.rollbacks++, g_ow_stats.replay += Now() - replay_start;
  }
  if (g_stats)
    g_t_topo += Now() - t5;
  Enter(ShownZone());
  snes_frame_counter = M.frame;
  g_ow.clock = M.clock;
  if (!replay && !panes)
    g_hooks->restore();
  if (g_stats) {
    g_t_round += Now() - t0;
    if (++g_rounds % 600 == 0) {
      printf("ow zones stats: %u rounds, zones %d, blob %zu bytes | ms/round %.3f: run %.3f draw %.3f flush %.3f save %.3f (%u) load %.3f (%u) topo %.3f | splits %u merges %u journal applied %u skipped %u | per save: %.0f bytes differ from the zone's previous frame, %.1f of %zu 4 KB pages\n", g_rounds,
             ZoneCount(), g_blob_size, g_t_round / 600, g_t_run / 600, g_t_draw / 600, g_t_flush / 600, g_n_save ? g_t_save / g_n_save : 0.0, g_n_save, g_n_load ? g_t_load / g_n_load : 0.0, g_n_load, g_t_topo / 600, g_splits,
             g_merges, g_journal_applied, g_journal_skipped, g_delta_n ? g_delta_bytes / g_delta_n : 0.0, g_delta_n ? g_delta_pages / g_delta_n : 0.0, (g_blob_size + 4095) / 4096);
      g_delta_bytes = g_delta_pages = g_delta_n = 0;
      fflush(stdout);
      g_t_run = g_t_draw = g_t_flush = g_t_save = g_t_load = g_t_topo = g_t_round = 0;
      g_n_save = g_n_load = 0;
    }
  }
}

// SMW_OW_ZONES_N=k: from frame 300 on, make the game k zones by copying zone 0 (the extra zones have no player: a cost measure).
static void ForceZones(void) {
  static int n = -1;
  if (n < 0)
    n = getenv("SMW_OW_ZONES_N") ? atoi(getenv("SMW_OW_ZONES_N")) : 0;
  if (n <= 1 || ZoneCount() >= n || M.frame < 300 || misc_game_mode != 0x14)
    return;
  for (int z = 1; z < n && z < kMaxZones; z++)
    if (!M.zone[z].used) {
      Enter(0);
      SaveLive(0);
      ByteArray_Resize(&g_blob[z], 0);
      ByteArray_AppendData(&g_blob[z], g_blob[0].data, g_blob[0].size);
      M.zone[z] = M.zone[0];
      M.zone[z].nslots = 0;
      for (int p = 0; p < kOwPlayers; p++)
        M.zone[z].slot_player[p] = -1;
    }
  Enter(ShownZone());
}

// SMW_OW_SEATS=1: with the self-check, on one machine, players come and go: every 200 frames the next of these is who is here.
static uint8_t TestSeats(uint8_t all) {
  static const uint8_t kSeats[] = {0xff, 0x01, 0x0b, 0x02, 0x0e, 0x0f, 0x08, 0x05};
  static int on = -1;
  if (on < 0) on = getenv("SMW_OW_SEATS") != NULL;
  return on && kSeats[M.frame / 200 % 8] & all ? kSeats[M.frame / 200 % 8] & all : all;
}

void OwZonesFrame(uint32_t inputs, const OwZonesHooks *hooks) {
  g_hooks = hooks;
  Round r = { .inputs = inputs, .apu = RtlApuPort2(), .here = (1u << (g_simultaneous_coop ? g_simultaneous_players : 1)) - 1 };
  for (int p = 2; p < kOwPlayers; p++) r.extra[p - 2] = RtlLocalPlayerInput(p);
  for (int p = 0; p < kOwPlayers; p++)
    r.ow[p] = *RtlOwPad(p);
  r.here = TestSeats(r.here);
  g_last = r;
  RunRound(&r, false, true);
}

// ---- Save, load and hash of the whole multi-zone state (the snapshot of one frame, for rollback and the self-check).

void OwZonesOnline(uint32_t pads, const uint16_t extra[kOwPlayers - 2], uint8_t apu, const OwPad ow[kOwPlayers], uint8_t here, const OwOrder *order, bool replay, int local, const OwZonesHooks *hooks) {
  g_local = local;
  g_hooks = hooks;
  Round r = { .inputs = pads, .apu = apu, .here = here };
  memcpy(r.extra, extra, sizeof(r.extra));
  memcpy(r.ow, ow, sizeof(r.ow));
  g_order = order;
  RunRound(&r, replay, false);
  if (order) OwOrderEnd();
  g_order = NULL;
  if (!replay) PrefetchTerrain();
}

static size_t SharedBytes(void) {
  return sizeof(g_parked) + sizeof(g_ow.chests) + sizeof(g_ow.raids) + sizeof(g_ow.dialogue) + sizeof(g_ow.claims) +
         sizeof(g_ow.sleeping) + sizeof(g_ow.lesson) + sizeof(g_ow.story) + sizeof(g_ow.bosses) + sizeof(g_ow.caps) + sizeof(g_ow.jars) + sizeof(g_ow.no_build) + sizeof(g_ow.forts) + sizeof(g_ow.beds) + sizeof(g_ow.refill) + sizeof(g_ow.satchels) + sizeof(g_ow.wells) + sizeof(g_ow.well_menu) + sizeof(g_ow.map) + sizeof(g_ow.farm) + sizeof(g_ow.folks) + sizeof(g_ow.yoshis) + sizeof(g_ow.towns) + sizeof(g_ow.jobs) + sizeof(g_ow.plans) + sizeof(g_ow.flow) + sizeof(g_ow.rules) + sizeof(g_ow.rules2) + sizeof(g_ow.pvp) + sizeof(g_ow.look) + sizeof(g_ow.extra) + sizeof(g_ow.emote) + sizeof(g_ow.quests) + sizeof(g_ow.settle);
}

void OwZonesSave(ByteArray *out) {
  Initialize();
  uint8_t *images[kMaxZones];
  for (int z = 0; z < kMaxZones; z++) images[z] = g_blob[z].data;
  ByteArray_Resize(out, OwZoneBytes(&M, g_blob[0].size) + SharedBytes());
  OwZoneTransfer(&M, images, g_blob[0].size, out->data, false);
  uint8_t *p = out->data + OwZoneBytes(&M, g_blob[0].size);
  memcpy(p, &g_ow.chests, sizeof(g_ow.chests)); p += sizeof(g_ow.chests);
  memcpy(p, &g_ow.raids, sizeof(g_ow.raids)); p += sizeof(g_ow.raids);
  memcpy(p, &g_ow.dialogue, sizeof(g_ow.dialogue)); p += sizeof(g_ow.dialogue);
  memcpy(p, &g_ow.claims, sizeof(g_ow.claims)); p += sizeof(g_ow.claims);
  memcpy(p, &g_ow.sleeping, sizeof(g_ow.sleeping)); p += sizeof(g_ow.sleeping);
  memcpy(p, &g_ow.beds, sizeof(g_ow.beds)); p += sizeof(g_ow.beds);
  memcpy(p, &g_ow.story, sizeof(g_ow.story)); p += sizeof(g_ow.story);
  memcpy(p, &g_ow.bosses, sizeof(g_ow.bosses)); p += sizeof(g_ow.bosses);
  memcpy(p, &g_ow.caps, sizeof(g_ow.caps)); p += sizeof(g_ow.caps);
  memcpy(p, &g_ow.jars, sizeof(g_ow.jars)); p += sizeof(g_ow.jars);
  memcpy(p, &g_ow.no_build, sizeof(g_ow.no_build)); p += sizeof(g_ow.no_build);
  memcpy(p, &g_ow.forts, sizeof(g_ow.forts)); p += sizeof(g_ow.forts);
  memcpy(p, &g_ow.refill, sizeof(g_ow.refill)); p += sizeof(g_ow.refill);
  memcpy(p, &g_ow.satchels, sizeof(g_ow.satchels)); p += sizeof(g_ow.satchels);
  memcpy(p, &g_ow.farm, sizeof(g_ow.farm)); p += sizeof(g_ow.farm);
  memcpy(p, &g_ow.wells, sizeof(g_ow.wells)); p += sizeof(g_ow.wells);
  memcpy(p, &g_ow.well_menu, sizeof(g_ow.well_menu)); p += sizeof(g_ow.well_menu);
  memcpy(p, &g_ow.map, sizeof(g_ow.map)); p += sizeof(g_ow.map);
  memcpy(p, &g_ow.folks, sizeof(g_ow.folks)); p += sizeof(g_ow.folks);
  memcpy(p, &g_ow.yoshis, sizeof(g_ow.yoshis)); p += sizeof(g_ow.yoshis);
  memcpy(p, &g_ow.towns, sizeof(g_ow.towns)); p += sizeof(g_ow.towns);
  memcpy(p, &g_ow.jobs, sizeof(g_ow.jobs)); p += sizeof(g_ow.jobs);
  memcpy(p, &g_ow.plans, sizeof(g_ow.plans)); p += sizeof(g_ow.plans);
  memcpy(p, &g_ow.flow, sizeof(g_ow.flow)); p += sizeof(g_ow.flow);
  memcpy(p, &g_ow.rules, sizeof(g_ow.rules)); p += sizeof(g_ow.rules);
  memcpy(p, &g_ow.rules2, sizeof(g_ow.rules2)); p += sizeof(g_ow.rules2);
  *p++ = g_ow.pvp;
  memcpy(p, g_ow.look, sizeof(g_ow.look)); p += sizeof(g_ow.look);
  memcpy(p, g_ow.extra, sizeof(g_ow.extra)); p += sizeof(g_ow.extra);
  memcpy(p, g_ow.emote, sizeof(g_ow.emote)); p += sizeof(g_ow.emote);
  memcpy(p, &g_ow.quests, sizeof(g_ow.quests)); p += sizeof(g_ow.quests);
  memcpy(p, &g_ow.settle, sizeof(g_ow.settle)); p += sizeof(g_ow.settle);
  memcpy(p, g_ow.lesson, sizeof(g_ow.lesson)); p += sizeof(g_ow.lesson);
  memcpy(p, g_parked, sizeof(g_parked));
}

void OwZonesLoad(const ByteArray *in) {
  uint8_t *images[kMaxZones];
  if (in->size < sizeof(M)) exit(1);
  memcpy(&M, in->data, sizeof(M));
  if (in->size != OwZoneBytes(&M, g_blob[0].size) + SharedBytes() || !OwStoreSeek(&g_ow.edits, M.head)) {
    fprintf(stderr, "Open world: invalid zone snapshot or expired journal position\n");
    exit(1);
  }
  for (int z = 0; z < kMaxZones; z++) {
    if (M.zone[z].used) ByteArray_Resize(&g_blob[z], g_blob[0].size);
    images[z] = g_blob[z].data;
  }
  OwZoneTransfer(&M, images, g_blob[0].size, in->data, true);
  uint8_t *p = in->data + OwZoneBytes(&M, g_blob[0].size);
  memcpy(&g_ow.chests, p, sizeof(g_ow.chests)); p += sizeof(g_ow.chests);
  memcpy(&g_ow.raids, p, sizeof(g_ow.raids)); p += sizeof(g_ow.raids);
  memcpy(&g_ow.dialogue, p, sizeof(g_ow.dialogue)); p += sizeof(g_ow.dialogue);
  memcpy(&g_ow.claims, p, sizeof(g_ow.claims)); p += sizeof(g_ow.claims);
  memcpy(&g_ow.sleeping, p, sizeof(g_ow.sleeping)); p += sizeof(g_ow.sleeping);
  memcpy(&g_ow.beds, p, sizeof(g_ow.beds)); p += sizeof(g_ow.beds);
  memcpy(&g_ow.story, p, sizeof(g_ow.story)); p += sizeof(g_ow.story);
  memcpy(&g_ow.bosses, p, sizeof(g_ow.bosses)); p += sizeof(g_ow.bosses);
  memcpy(&g_ow.caps, p, sizeof(g_ow.caps)); p += sizeof(g_ow.caps);
  memcpy(&g_ow.jars, p, sizeof(g_ow.jars)); p += sizeof(g_ow.jars);
  memcpy(&g_ow.no_build, p, sizeof(g_ow.no_build)); p += sizeof(g_ow.no_build);
  memcpy(&g_ow.forts, p, sizeof(g_ow.forts)); p += sizeof(g_ow.forts);
  memcpy(&g_ow.refill, p, sizeof(g_ow.refill)); p += sizeof(g_ow.refill);
  memcpy(&g_ow.satchels, p, sizeof(g_ow.satchels)); p += sizeof(g_ow.satchels);
  memcpy(&g_ow.farm, p, sizeof(g_ow.farm)); p += sizeof(g_ow.farm);
  memcpy(&g_ow.wells, p, sizeof(g_ow.wells)); p += sizeof(g_ow.wells);
  memcpy(&g_ow.well_menu, p, sizeof(g_ow.well_menu)); p += sizeof(g_ow.well_menu);
  memcpy(&g_ow.map, p, sizeof(g_ow.map)); p += sizeof(g_ow.map);
  memcpy(&g_ow.folks, p, sizeof(g_ow.folks)); p += sizeof(g_ow.folks);
  memcpy(&g_ow.yoshis, p, sizeof(g_ow.yoshis)); p += sizeof(g_ow.yoshis);
  memcpy(&g_ow.towns, p, sizeof(g_ow.towns)); p += sizeof(g_ow.towns);
  memcpy(&g_ow.jobs, p, sizeof(g_ow.jobs)); p += sizeof(g_ow.jobs);
  memcpy(&g_ow.plans, p, sizeof(g_ow.plans)); p += sizeof(g_ow.plans);
  memcpy(&g_ow.flow, p, sizeof(g_ow.flow)); p += sizeof(g_ow.flow);
  memcpy(&g_ow.rules, p, sizeof(g_ow.rules)); p += sizeof(g_ow.rules);
  memcpy(&g_ow.rules2, p, sizeof(g_ow.rules2)); p += sizeof(g_ow.rules2);
  g_ow.pvp = *p++;
  memcpy(g_ow.look, p, sizeof(g_ow.look)); p += sizeof(g_ow.look);
  memcpy(g_ow.extra, p, sizeof(g_ow.extra)); p += sizeof(g_ow.extra);
  memcpy(g_ow.emote, p, sizeof(g_ow.emote)); p += sizeof(g_ow.emote);
  memcpy(&g_ow.quests, p, sizeof(g_ow.quests)); p += sizeof(g_ow.quests);
  memcpy(&g_ow.settle, p, sizeof(g_ow.settle)); p += sizeof(g_ow.settle);
  memcpy(g_ow.lesson, p, sizeof(g_ow.lesson)); p += sizeof(g_ow.lesson);
  memcpy(g_parked, p, sizeof(g_parked));
  g_ow.clock = M.clock;
  OwWorldSetRules(g_ow.rules);
  g_live = -1;
  Enter(ShownZone());
  snes_frame_counter = M.frame;
}

// ---- For a machine that joins (ticket 248): a snapshot of this machine's, and the edits the world had then.

bool OwZonesReadySnapshot(const ByteArray *in) {
  return g_ow_zones && in->size >= sizeof(Meta) && ((const Meta *)in->data)->restored;
}

// snapshot size, snapshot, store. With out NULL: only its size.
size_t OwZonesPackWorld(const ByteArray *in, uint8_t *out) {
  Meta m;
  memcpy(&m, in->data, sizeof(m));
  uint32_t from = m.head, now = OwStoreHead(&g_ow.edits), size = (uint32_t)in->size;
  for (int z = 0; z < kMaxZones; z++)
    if (m.zone[z].used && m.zone[z].cursor < from) from = m.zone[z].cursor;
  if (!OwStoreSeek(&g_ow.edits, m.head)) return 0;
  size_t n = 4 + size + OwStorePack(&g_ow.edits, from, out ? out + 4 + size : NULL);
  OwStoreSeek(&g_ow.edits, now);
  if (out) memcpy(out, &size, 4), memcpy(out + 4, in->data, size);
  return n;
}

// This machine has booted the same world. False: not a world this build can load.
bool OwZonesUnpackWorld(const uint8_t *p, size_t n) {
  uint32_t size;
  Meta m;
  if (n < 4 + sizeof(m)) return false;
  memcpy(&size, p, 4), memcpy(&m, p + 4, sizeof(m));
  if (size > n - 4 || size != OwZoneBytes(&m, g_blob[0].size) + SharedBytes() ||
      !OwStoreUnpack(&g_ow.edits, p + 4 + size, n - 4 - size) || OwStoreHead(&g_ow.edits) != m.head) return false;
  ByteArray in = { .data = (uint8_t *)p + 4, .size = size };
  OwZonesLoad(&in);
  snes_frame_counter = M.frame;
  return true;
}

static uint32_t Fnv(uint32_t h, const void *d, size_t n) {
  for (size_t i = 0; i < n; i++)
    h = (h ^ ((const uint8_t *)d)[i]) * 16777619u;
  return h;
}

typedef struct ZoneHash { SaveLoadInfo base; uint32_t hash; } ZoneHash;
static void HashContext(SaveLoadInfo *sli, void *data, size_t n) {
  ZoneHash *ctx = (ZoneHash *)sli;
  ctx->hash = Fnv(ctx->hash, data, n);
}

// Every zone's gameplay hash (g_ram, SRAM, g_ow without the edit store), then the shared state. Loads each zone: a check, not a per-frame cost.
uint32_t OwZonesHash(void) {
  g_live = -1;  // Hash the saved image even when this machine displays the first zone.
  uint32_t h = 2166136261u;
  for (int z = 0; z < kMaxZones; z++)
    if (M.zone[z].used) {
      Enter(z);
      g_ow_zone_blob = true;
      double th = g_stats ? Now() : 0;
      ZoneHash ctx = { { HashContext }, CoopGameplayHash() };
      SmwSimultaneousSaveLoad(&ctx.base);
      uint32_t zh = ctx.hash;
      if (g_stats) g_hash_ms = Now() - th;
      g_ow_zone_blob = false;
      h = Fnv(h, &zh, sizeof(zh));
    }
  h = Fnv(h, &M, sizeof(M));
  h = Fnv(h, &g_ow.raids, sizeof(g_ow.raids));
  h = Fnv(h, &g_ow.chests, sizeof(g_ow.chests));
  h = Fnv(h, &g_ow.claims, sizeof(g_ow.claims));
  h = Fnv(h, &g_ow.sleeping, sizeof(g_ow.sleeping));
  h = Fnv(h, &g_ow.beds, sizeof(g_ow.beds));
  h = Fnv(h, &g_ow.story, sizeof(g_ow.story));
  h = Fnv(h, &g_ow.bosses, sizeof(g_ow.bosses));
  h = Fnv(h, &g_ow.caps, sizeof(g_ow.caps));
  h = Fnv(h, &g_ow.jars, sizeof(g_ow.jars));
  h = Fnv(h, &g_ow.no_build, sizeof(g_ow.no_build));
  h = Fnv(h, &g_ow.forts, sizeof(g_ow.forts));
  h = Fnv(h, &g_ow.dialogue, sizeof(g_ow.dialogue));
  h = Fnv(h, &g_ow.refill, sizeof(g_ow.refill));
  h = Fnv(h, &g_ow.satchels, sizeof(g_ow.satchels));
  h = Fnv(h, &g_ow.farm, sizeof(g_ow.farm));
  h = Fnv(h, &g_ow.wells, sizeof(g_ow.wells));
  h = Fnv(h, &g_ow.well_menu, sizeof(g_ow.well_menu));
  h = Fnv(h, &g_ow.map, sizeof(g_ow.map));
  h = Fnv(h, &g_ow.folks, sizeof(g_ow.folks));
  h = Fnv(h, &g_ow.yoshis, sizeof(g_ow.yoshis));
  h = Fnv(h, &g_ow.towns, sizeof(g_ow.towns));
  h = Fnv(h, &g_ow.jobs, sizeof(g_ow.jobs));
  h = Fnv(h, &g_ow.plans, sizeof(g_ow.plans));
  h = Fnv(h, &g_ow.flow, sizeof(g_ow.flow));
  h = Fnv(h, &g_ow.rules, sizeof(g_ow.rules));
  h = Fnv(h, &g_ow.rules2, sizeof(g_ow.rules2));
  h = Fnv(h, &g_ow.pvp, sizeof(g_ow.pvp));
  h = Fnv(h, g_ow.look, sizeof(g_ow.look));
  h = Fnv(h, g_ow.extra, sizeof(g_ow.extra));
  h = Fnv(h, g_ow.emote, sizeof(g_ow.emote));
  h = Fnv(h, &g_ow.quests, sizeof(g_ow.quests));
  h = Fnv(h, &g_ow.settle, sizeof(g_ow.settle));
  h = Fnv(h, g_ow.lesson, sizeof(g_ow.lesson));
  h = Fnv(h, g_parked, sizeof(g_parked));
  uint64_t store = OwStoreHash(&g_ow.edits);
  h = Fnv(h, &store, sizeof(store));
  Enter(ShownZone());
  snes_frame_counter = M.frame;  // A server nobody plays on counts on while its zones stand still.
  return h;
}

void OwZonesSelfCheck(uint32_t inputs) {
  (void)inputs;
  static ByteArray state;
  static Round rec[kSelfCheckFrames];
  static int tick, recorded;
  static bool saved;
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_SELFCHECK") != NULL;
  if (!enabled || !g_ow.booted || !M.started)
    return;
  static bool checked;
  if (!checked && !g_ow.arena)
    OwLevelCheck(), checked = true;
  if (!saved) {
    if (++tick < kSelfCheckPeriod)
      return;
    tick = recorded = 0;
    double t = Now();
    RtlSaveRollbackState(&state);
    if (g_stats)
      printf("ow zones: multi-zone snapshot %zu bytes (%d zones), saved in %.3f ms\n", state.size, ZoneCount(), Now() - t), fflush(stdout);
    saved = true;
    return;
  }
  rec[recorded++] = g_last;
  if (recorded < kSelfCheckFrames)
    return;
  uint32_t live = CoopGameplayHash(), counter = M.frame;
  int zones_live = ZoneCount();
  double t = Now();
  RtlLoadRollbackState(&state);
  double t_load = Now() - t;
  for (int i = 0; i < kSelfCheckFrames; i++)
    RunRound(&rec[i], true, false);
  uint32_t again = CoopGameplayHash();
  saved = false;
  if (live != again) {
    printf("ow zones selfcheck: MISMATCH frame %u (live %08x, replay %08x, zones %d vs %d)\n", counter, live, again, zones_live, ZoneCount());
    fflush(stdout);
    exit(1);
  }
  printf("ow zones selfcheck: frame %u ok (%d zones, snapshot %zu bytes, load %.3f ms, hash %08x, %.3f ms to hash one zone)\n", counter, zones_live, state.size, t_load, live, g_hash_ms);
  fflush(stdout);
}

// SMW_OW_ZONES_WALK=1: player 0 walks right and player 1 left until they are in different zones; at tick 400 player 0
// digs the tile under its feet and at tick 520 player 1 does; from tick 3600 both turn round and walk back to meet.
// SMW_OW_ZONES_WALK=2: the same without the walk back. SMW_OW_ZONES_WALK=3: four players (--simultaneous-coop 4): 1 and 3 right, 2 and 4 left, 3 and 4 walking. Jumps in bursts, like SMW_OW_WALK.
bool OwZonesPad(uint32_t *inputs) {
  static int enabled = -1;
  static unsigned tick;
  if (enabled < 0)
    enabled = getenv("SMW_OW_ZONES_WALK") ? atoi(getenv("SMW_OW_ZONES_WALK")) : 0;
  if (!enabled)
    return false;
  if (!g_ow.booted || misc_game_mode != 0x14)
    return true;
  unsigned t = tick++;
  uint32_t pad[kOwPlayers] = {0};
  bool back = enabled == 1 && t >= 3600;
  int players = enabled >= 4 ? g_simultaneous_players : enabled == 3 ? 4 : 2;
  for (int p = 0; p < players; p++) {
    // Walk 4: local parties of 2-4 part, wait, then retrace their steps.
    if (enabled == 4) {
      unsigned lag = p < 2 ? 0 : 40;
      bool walk = (t >= 60 + lag && t < 180) || (t >= 280 && t < 400 - lag);
      pad[p] = walk ? ((p & 1) == (t >= 280) ? 0x80 : 0x40) | (t % 40 < 16) : 0;
      continue;
    }
    // Walk 5: any number in one place, each jumping and turning at another time. Walk 6: they walk off one after another.
    if (enabled == 5) {
      pad[p] = ((t + 60 * p) / 90 % 2 ? 0x80 : 0x40) | ((t + 13 * p) % 50 < 14 ? 0x1 : 0);
      continue;
    }
    if (enabled == 6) {
      pad[p] = t < 60 + 150u * (p / 2) ? 0 : (p & 1 ? 0x40 : 0x80) | ((t + 20 * p) % 40 < 16 ? 0x1 : 0) | 0x2;
      continue;
    }
    bool right = (p & 1) == 0 ? !back : back;
    bool run = p < 2;  // Players 3 and 4 only walk, so they fall behind players 1 and 2 and split off too.
    pad[p] = t < 60 ? 0 : (right ? 0x80 : 0x40) | ((t + 20 * p) % 40 < 16 ? 0x1 : 0) | (t < 200 || !run ? 0 : 0x2);  // Y held from tick 200 is the run.
  }
  static const unsigned kDig[2] = {400, 520};
  for (int p = 0; p < 2; p++) {
    unsigned d = t - kDig[p];
    if (enabled < 4 && t >= kDig[p] && d < 70)
      pad[p] = d < 24 ? 0 : (d < 60 ? 0x20 | kPadBreak : 0);
  }
  OwPad ow[kOwPlayers];
  for (int p = 0; p < kOwPlayers; p++) {
    ow[p] = OwPadFromScript(pad[p]);
    pad[p] &= 0xfff;
  }
  RtlSetOwPads(ow);
  *inputs = (*inputs & 0xC0000000u) | pad[0] | pad[1] << 12;
  uint16_t extra[kOwPlayers - 2];
  for (int p = 2; p < kOwPlayers; p++) extra[p - 2] = pad[p];
  RtlSetExtraInputs(extra);
  return true;
}
