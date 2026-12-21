// Spike 106: one game state per zone, swapped each frame (SMW_OW_ZONES=1, offline). See
// docs/open-world/spikes/S11-independent-players.md.
//
// A zone is a whole game: g_ram, the CPU/DMA/PPU/cart state, the co-op contexts and g_ow, saved as a rollback state (the
// same bytes RtlSaveRollbackState makes). What is shared by every zone stays outside the blobs: the world's edit store
// (g_ow.edits, left out of a blob by g_ow_zone_blob), the frame counter, the day/night clock, the audio port value and the
// edit journal. Each frame, for each zone in index order: load its blob, apply the journal's edits that fall in its window,
// run one frame with the pads of its players, run the PPU half, flush its window's edits into the store, save the blob.
// Players belong to one zone each; split and merge happen between frames, in fixed order, from integer positions only.
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "ow_zones.h"
#include "coop.h"
#include "ow_edit.h"
#include "ow_level.h"
#include "ow_mode.h"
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
  kMaxZones = 4, kJournal = 64, kSplitDx = 288, kSplitDy = 128,  // A player further than this from slot 0 leaves for a zone of its own.
  kMergeDx = 96, kMergeDy = 48,                                   // Two zones' first players closer than this become one zone.
  kSelfCheckPeriod = 300, kSelfCheckFrames = 60,
};

typedef struct JEntry { uint16_t wx, wy; uint8_t tile, origin, pending, pad; } JEntry;  // pending: zones that have not applied it.
// wx/wy: each slot's world position in px after its last run, so the splits and merges are decided without loading anything.
typedef struct ZoneMeta { uint8_t used, nslots, coop_ok; int8_t slot_player[4]; uint8_t pad; int32_t wx[4], wy[4]; } ZoneMeta;
typedef struct Round { uint32_t inputs, extra; uint8_t apu; uint8_t pad[3]; } Round;

// The state outside the blobs. Meta is saved and hashed as raw bytes: no padding (explicit pads, zeroed on init).
typedef struct Meta {
  uint32_t frame, clock, started, journal_n;
  ZoneMeta zone[kMaxZones];
  JEntry journal[kJournal];
} Meta;

static Meta M;
static ByteArray g_blob[kMaxZones];
static int g_live = -1;       // The zone loaded in the game now; -1 when it is none of them.
static int g_running = -1;    // The zone being run (OwZonesNoteEdit's origin).
static bool g_applying, g_edited;
static const OwZonesHooks *g_hooks;
static Round g_last;
static int g_local;            // The player this machine shows (SMW_OW_ZONES_LOCAL).

// SMW_OW_ZONES_STATS=1: timings (ms) per round, printed every 600 rounds.
static bool g_stats, g_skipdraw, g_delta;  // SMW_OW_ZONES_STATS=2 also counts how much each frame changes a blob (slows the run).
static double g_t_save, g_t_load, g_t_run, g_t_draw, g_t_flush, g_t_topo, g_t_round;
static unsigned g_n_save, g_n_load, g_rounds, g_splits, g_merges, g_journal_applied, g_journal_skipped;
static size_t g_blob_size;

static double Now(void) {
  struct timespec ts;
  clock_gettime(CLOCK_MONOTONIC, &ts);
  return ts.tv_sec * 1000.0 + ts.tv_nsec / 1e6;
}

bool OwZonesOn(void) {
  static int on = -1;
  if (on < 0) {
    on = getenv("SMW_OW_ZONES") != NULL && g_ow.active && g_simultaneous_coop;
    g_ow_zones = on;
    g_stats = getenv("SMW_OW_ZONES_STATS") != NULL;
    g_delta = g_stats && atoi(getenv("SMW_OW_ZONES_STATS")) == 2;
    g_skipdraw = getenv("SMW_OW_ZONES_SKIPDRAW") != NULL;
    g_local = getenv("SMW_OW_ZONES_LOCAL") ? atoi(getenv("SMW_OW_ZONES_LOCAL")) & 3 : 0;
  }
  return on;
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
  PART(SmwSimultaneousSaveLoad(&c.base));
  g_ow_zone_blob = true;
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

// ---- The journal: edits made in one zone that every other zone must apply to its table (in index order, one frame at most late).

void OwZonesNoteEdit(int wx, int wy, uint8_t tile) {
  if (!g_ow_zones || g_applying || g_running < 0)
    return;
  g_edited = true;
  uint8_t others = 0;
  for (int z = 0; z < kMaxZones; z++)
    if (M.zone[z].used && z != g_running)
      others |= 1 << z;
  if (!others)
    return;
  if (M.journal_n >= kJournal) {  // Cannot happen at the rates a player can edit; the build must make this a hard limit.
    fprintf(stderr, "ow zones: journal full, edit at %d,%d not shared\n", wx, wy);
    return;
  }
  M.journal[M.journal_n++] = (JEntry){ (uint16_t)wx, (uint16_t)wy, tile, (uint8_t)g_running, others, 0 };
}

static void ApplyJournal(int z) {
  bool any = false;
  for (uint32_t i = 0; i < M.journal_n; i++) {
    JEntry *e = &M.journal[i];
    if (!(e->pending & (1 << z)))
      continue;
    e->pending &= ~(1 << z);
    int x = e->wx - g_ow.window_x0, y = e->wy - g_ow.window_y0;
    if (x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH) {
      g_journal_skipped++;  // Outside this window: the store has it (the origin zone flushed), and loading a window reads the store.
      continue;
    }
    g_applying = true;
    bool ok = OwSetTile(x, y, OwTileToMap16(e->tile));
    g_applying = false;
    g_journal_applied++;
    any = true;
    if (getenv("SMW_OW_LOG"))
      printf("ow zones: frame %u zone %d applies the edit of zone %d at world %d,%d tile %d: %s, table now %d\n", M.frame, z, e->origin, e->wx, e->wy, e->tile, ok ? "ok" : "REFUSED", OwTileAt(e->wx, y)), fflush(stdout);
  }
  (void)any;
  uint32_t n = 0;  // Drop the entries every zone has seen.
  for (uint32_t i = 0; i < M.journal_n; i++)
    if (M.journal[i].pending)
      M.journal[n++] = M.journal[i];
  M.journal_n = n;
}

// ---- Slots: a zone's players are its co-op slots 0..nslots-1; slot 0 is the native player.

static void SwapOwSlot(int a, int b) {
#define SW(f) do { __typeof__(g_ow.f[0]) t = g_ow.f[a]; g_ow.f[a] = g_ow.f[b]; g_ow.f[b] = t; } while (0)
  SW(inv); SW(hp); SW(dig_cooldown); SW(edit_mode); SW(mine_x); SW(mine_y); SW(mine_left); SW(mine_total); SW(mine_held);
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
  for (uint32_t i = 0; i < M.journal_n; i++)  // The copy has what the original has applied.
    if (M.journal[i].pending & (1 << z))
      M.journal[i].pending |= 1 << nz;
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
  NotePositions(nz);
  SaveLive(nz);
}

static void Merge(int a, int b) {  // a < b; zone b has one player, who joins zone a as its last slot. a's sprites and camera win.
  uint8_t *img = (uint8_t *)malloc(0x2000);
  Enter(b);
  SmwPlayerCtxStore(0);
  SmwPlayerCtxGet(0, img);
  OwInv inv = g_ow.inv[0];
  OwHp hp = g_ow.hp[0];
  int wx = WorldX(0), wy = WorldY(0), player = M.zone[b].slot_player[0];
  int bx0 = g_ow.window_x0, by0 = g_ow.window_y0;
  Enter(a);
  int s = M.zone[a].nslots;
  if (getenv("SMW_OW_LOG") || g_stats)
    printf("ow zones: frame %u MERGE zone %d (player %d, window x0 %d y0 %d) into zone %d (x0 %d y0 %d) as slot %d; world x %d y %d\n", M.frame, b, player, bx0, by0, a, g_ow.window_x0, g_ow.window_y0, s, wx, wy), fflush(stdout);
  g_merges++;
  SmwCoopActivateSlot(s);
  SmwPlayerCtxPut(s, img);
  uint16 x = (uint16)(wx - g_ow.window_x0 * 16), y = (uint16)(wy - g_ow.window_y0 * 16);
  *(uint16 *)SmwPlayerCtxByte(s, &player_xpos) = *(uint16 *)SmwPlayerCtxByte(s, &player_current_xpos) = x;
  *(uint16 *)SmwPlayerCtxByte(s, &player_ypos) = *(uint16 *)SmwPlayerCtxByte(s, &player_current_ypos) = y;
  g_ow.inv[s] = inv, g_ow.hp[s] = hp;
  g_ow.mine_left[s] = 0, g_ow.edit_mode[s] = 0, g_ow.dig_cooldown[s] = 0;
  M.zone[a].slot_player[s] = (int8_t)player;
  M.zone[a].nslots++;
  SaveLive(a);
  M.zone[b].used = 0;
  ByteArray_Resize(&g_blob[b], 0);
  for (uint32_t i = 0; i < M.journal_n; i++)
    M.journal[i].pending &= ~(1 << b);
  free(img);
}

static void NotePositions(int z) {  // Zone z is live, after its frame.
  M.zone[z].coop_ok = CoopRunning(z);
  for (int s = 0; s < M.zone[z].nslots; s++)
    M.zone[z].wx[s] = WorldX(s), M.zone[z].wy[s] = WorldY(s);
  static int trace = -1;
  if (trace < 0)
    trace = getenv("SMW_OW_ZONES_TRACE") ? atoi(getenv("SMW_OW_ZONES_TRACE")) : 0;
  if (trace && M.frame % trace == 0 && g_running == z)
    printf("ow zones trace: frame %u zone %d x0 %d y0 %d players %d,%d,%d,%d world x %d y %d (col %d row %d)\n", M.frame, z, g_ow.window_x0, g_ow.window_y0, M.zone[z].slot_player[0], M.zone[z].slot_player[1], M.zone[z].slot_player[2], M.zone[z].slot_player[3],
           M.zone[z].wx[0], M.zone[z].wy[0], M.zone[z].wx[0] >> 4, M.zone[z].wy[0] >> 4), fflush(stdout);
}

// Between frames, fixed order: splits first (zone index order), then merges (pairs in index order).
static void Topology(void) {
  for (int z = 0; z < kMaxZones; z++) {
    if (!M.zone[z].used || M.zone[z].nslots < 2 || !M.zone[z].coop_ok)
      continue;
    for (int s = 1; s < M.zone[z].nslots; s++) {
      int dx = M.zone[z].wx[s] - M.zone[z].wx[0], dy = M.zone[z].wy[s] - M.zone[z].wy[0], nz = -1;
      if (abs(dx) <= kSplitDx && abs(dy) <= kSplitDy)
        continue;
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
      if (!za->used || !zb->used || zb->nslots != 1 || za->nslots < 1 || za->nslots + 1 > kSmwMaxPlayers || !za->coop_ok && za->nslots > 1 || !zb->coop_ok && zb->nslots > 1)
        continue;
      if (abs(zb->wx[0] - za->wx[0]) >= kMergeDx || abs(zb->wy[0] - za->wy[0]) >= kMergeDy)
        continue;
      Enter(a);
      if (misc_game_mode != 0x14)
        continue;
      int col = (zb->wx[0] >> 4) - g_ow.window_x0, row = (zb->wy[0] >> 4) - g_ow.window_y0;
      if (col < 16 || col >= kOwWindowW - 16 || row < 2 || row >= kOwWindowH - 2)
        continue;  // Zone b's player is not inside a's window (or too near its edge): wait.
      Merge(a, b);
      NotePositions(a);
    }
}

// ---- One round.

static uint16_t PadOf(const Round *r, int player) {
  return player < 0 ? 0 : player < 2 ? (r->inputs >> (12 * player)) & 0xfff : (r->extra >> (12 * (player - 2))) & 0xfff;
}

static void ForceZones(void);

static void RunRound(const Round *r, bool replay) {
  double t0 = g_stats ? Now() : 0;
  if (!M.started) {  // The first round: zone 0 is the game as it is, with every player in it.
    M.started = 1;
    M.frame = snes_frame_counter;
    M.clock = g_ow.clock;
    M.zone[0].used = 1;
    M.zone[0].nslots = (uint8_t)g_simultaneous_players;
    for (int p = 0; p < 4; p++)
      M.zone[0].slot_player[p] = (int8_t)(p < g_simultaneous_players ? p : -1);
    g_live = 0;
  }
  int shown = ShownZone();
  for (int z = 0; z < kMaxZones; z++) {
    if (!M.zone[z].used)
      continue;
    Enter(z);
    g_running = z;
    g_edited = false;
    snes_frame_counter = M.frame;
    g_ow.clock = M.clock;
    ApplyJournal(z);
    uint32_t pads[4] = {0, 0, 0, 0};
    for (int s = 0; s < 4; s++)
      pads[s] = s < M.zone[z].nslots ? PadOf(r, M.zone[z].slot_player[s]) : 0;
    bool show = z == shown && !replay;
    RtlCoopInput in = { (r->inputs & 0xC0000000u) | pads[0] | pads[1] << 12, r->apu, pads[2] | pads[3] << 12, !show };
    double t1 = g_stats ? Now() : 0;
    RtlRunCoopFrame(&in, !show);
    double t2 = g_stats ? Now() : 0;
    g_ppu_skip_draw = !show && g_skipdraw;  // SMW_OW_ZONES_SKIPDRAW=1: a hidden zone does not draw pixels.
    g_hooks->draw();
    g_ppu_skip_draw = false;
    if (show)
      g_hooks->capture();
    double t3 = g_stats ? Now() : 0;
    if (g_edited) {
      OwFlushWindow();  // The edit store is the shared truth: the zone's window goes into it now.
      g_edited = false;
    }
    double t4 = g_stats ? Now() : 0;
    NotePositions(z);
    SaveLive(z);
    g_running = -1;
    if (g_stats)
      g_t_run += t2 - t1, g_t_draw += t3 - t2, g_t_flush += t4 - t3;
  }
  M.frame++;
  M.clock++;
  double t5 = g_stats ? Now() : 0;
  ForceZones();
  Topology();
  if (g_stats)
    g_t_topo += Now() - t5;
  Enter(ShownZone());
  snes_frame_counter = M.frame;
  g_ow.clock = M.clock;
  if (!replay)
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

// SMW_OW_ZONES_N=k: from frame 120 on, make the game k zones by copying zone 0 (the extra zones have no player: a cost measure).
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
      M.zone[z].used = 1, M.zone[z].nslots = 0;
      for (int p = 0; p < 4; p++)
        M.zone[z].slot_player[p] = -1;
    }
  Enter(ShownZone());
}

void OwZonesFrame(uint32_t inputs, const OwZonesHooks *hooks) {
  g_hooks = hooks;
  Round r = { inputs, (uint32_t)(RtlLocalPlayerInput(2) | (uint32_t)RtlLocalPlayerInput(3) << 12), RtlApuPort2(), { 0 } };
  g_last = r;
  RunRound(&r, false);
}

// ---- Save, load and hash of the whole multi-zone state (the snapshot of one frame, for rollback and the self-check).

static void Put(ByteArray *a, const void *p, size_t n) { ByteArray_AppendData(a, (const uint8 *)p, n); }

static void SaveAll(ByteArray *out) {
  ByteArray_Resize(out, 0);
  Put(out, &M, sizeof(M));
  Put(out, &g_ow.edits.count, sizeof(g_ow.edits.count));
  Put(out, g_ow.edits.e, g_ow.edits.count * sizeof(OwEdit));
  for (int z = 0; z < kMaxZones; z++)
    if (M.zone[z].used) {
      uint32_t n = (uint32_t)g_blob[z].size;
      Put(out, &n, sizeof(n));
      Put(out, g_blob[z].data, n);
    }
}

static void LoadAll(const ByteArray *in) {
  const uint8 *p = in->data;
  memcpy(&M, p, sizeof(M)), p += sizeof(M);
  memcpy(&g_ow.edits.count, p, sizeof(g_ow.edits.count)), p += sizeof(g_ow.edits.count);
  memcpy(g_ow.edits.e, p, g_ow.edits.count * sizeof(OwEdit)), p += g_ow.edits.count * sizeof(OwEdit);
  for (int z = 0; z < kMaxZones; z++) {
    ByteArray_Resize(&g_blob[z], 0);
    if (M.zone[z].used) {
      uint32_t n;
      memcpy(&n, p, sizeof(n)), p += sizeof(n);
      ByteArray_AppendData(&g_blob[z], p, n), p += n;
    }
  }
  g_live = -1;
  Enter(ShownZone());
}

static uint32_t Fnv(uint32_t h, const void *d, size_t n) {
  for (size_t i = 0; i < n; i++)
    h = (h ^ ((const uint8_t *)d)[i]) * 16777619u;
  return h;
}

// Every zone's gameplay hash (g_ram, SRAM, g_ow without the edit store), then the shared state. Loads each zone: a check, not a per-frame cost.
static uint32_t HashAll(void) {
  uint32_t h = 2166136261u;
  for (int z = 0; z < kMaxZones; z++)
    if (M.zone[z].used) {
      Enter(z);
      g_ow_zone_blob = true;
      double th = Now();
      uint32_t zh = CoopGameplayHash();
      g_hash_ms = Now() - th;
      g_ow_zone_blob = false;
      h = Fnv(h, &zh, sizeof(zh));
    }
  h = Fnv(h, &M, sizeof(M));
  h = Fnv(h, &g_ow.edits.count, sizeof(g_ow.edits.count));
  h = Fnv(h, g_ow.edits.e, g_ow.edits.count * sizeof(OwEdit));
  Enter(ShownZone());
  return h;
}

// SMW_OW_ZONES_VERIFY=1 (inside the self-check, every period): for every zone, every stored edit inside its window must be the tile in its table.
static void VerifyEdits(void) {
  int bad = 0, checked = 0;
  for (int z = 0; z < kMaxZones; z++)
    if (M.zone[z].used) {
      Enter(z);
      for (uint32_t i = 0; i < g_ow.edits.count; i++) {
        const OwEdit *e = &g_ow.edits.e[i];
        int x = e->x - g_ow.window_x0, y = e->y - g_ow.window_y0;
        if (x < 0 || x >= kOwWindowW || y < 0 || y >= kOwWindowH)
          continue;
        checked++;
        bad += OwTileAt(e->x, y) != e->tile;
      }
    }
  Enter(ShownZone());
  printf("ow zones: frame %u edit check: %d store edits seen in a zone window, %d differ from that zone's table (store %u edits, %d zones)\n", M.frame, checked, bad, (unsigned)g_ow.edits.count, ZoneCount());
  fflush(stdout);
}

void OwZonesSelfCheck(uint32_t inputs) {
  (void)inputs;
  static ByteArray state;
  static Round rec[kSelfCheckFrames];
  static int tick, recorded;
  static bool saved, verify = false, verify_init = false;
  if (!verify_init)
    verify = getenv("SMW_OW_ZONES_VERIFY") != NULL, verify_init = true;
  static int enabled = -1;
  if (enabled < 0)
    enabled = getenv("SMW_OW_SELFCHECK") != NULL;
  if (!enabled || !g_ow.booted || !M.started)
    return;
  if (!saved) {
    if (++tick < kSelfCheckPeriod)
      return;
    tick = recorded = 0;
    double t = Now();
    SaveAll(&state);
    if (g_stats)
      printf("ow zones: multi-zone snapshot %zu bytes (%d zones), saved in %.3f ms\n", state.size, ZoneCount(), Now() - t), fflush(stdout);
    saved = true;
    return;
  }
  rec[recorded++] = g_last;
  if (recorded < kSelfCheckFrames)
    return;
  uint32_t live = HashAll(), counter = M.frame;
  int zones_live = ZoneCount();
  if (verify)
    VerifyEdits();
  double t = Now();
  LoadAll(&state);
  double t_load = Now() - t;
  for (int i = 0; i < kSelfCheckFrames; i++)
    RunRound(&rec[i], true);
  uint32_t again = HashAll();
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
  uint32_t pad[4] = {0, 0, 0, 0};
  bool back = enabled == 1 && t >= 3600;
  int players = enabled == 3 ? 4 : 2;
  for (int p = 0; p < players; p++) {
    bool right = (p & 1) == 0 ? !back : back;
    bool run = p < 2;  // Players 3 and 4 only walk, so they fall behind players 1 and 2 and split off too.
    pad[p] = t < 60 ? 0 : (right ? 0x80 : 0x40) | ((t + 20 * p) % 40 < 16 ? 0x1 : 0) | (t < 200 || !run ? 0 : 0x2);  // Y held from tick 200 is the run.
  }
  static const unsigned kDig[2] = {400, 520};
  for (int p = 0; p < 2; p++) {
    unsigned d = t - kDig[p];
    if (t >= kDig[p] && d < 70)
      pad[p] = d < 24 ? 0 : (d < 60 ? 0x22 : 0);
  }
  *inputs = (*inputs & 0xC0000000u) | pad[0] | pad[1] << 12;
  RtlSetExtraInputs(pad[2] | pad[3] << 12);
  return true;
}
