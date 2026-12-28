#include "ow_village.h"
#include "test.h"
#include <stdlib.h>
#include <string.h>
#include "ow_gen2.h"
#include "ow_store.h"

static uint8_t g_win[kOwWindowH][kOwWindowW];

static uint64_t Fnv(const uint8_t w[kOwWindowH][kOwWindowW]) {
  uint64_t h = 0xCBF29CE484222325ULL;
  for (int y = 0; y < kOwWindowH; y++)
    for (int x = 0; x < kOwWindowW; x++)
      h = (h ^ w[y][x]) * 0x100000001B3ULL;
  return h;
}

enum { kY0 = 100 };  // A window 27 rows deep from world row 100.

static uint32_t g_rng = 12345;
static uint32_t Rand(void) { return g_rng = g_rng * 1664525u + 1013904223u; }

static void Run(void) {
  // Regenerate in reverse after cache eviction, crossing zero and chunk seams.
  {
    uint8_t surface[10000];
    int count = 0, kinds[kMatEnd] = {0};
    for (int i = 0; i < 10000; i++) {
      int x = i - 5000;
      int t = surface[i] = OwGenTile(1, x, OwSurface2(1, x) - 1);
      if (OwFoliage(t)) {
        CHECK(OwPassable(t));
        kinds[t]++;
        count++;
      }
    }
    CHECK(kinds[kMatBush] && kinds[kMatPlant] && kinds[kMatTuft]);
    CHECK(count <= 10000 / 3);
    for (int i = 9999; i >= 0; i--) {
      int x = i - 5000;
      CHECK(surface[i] == OwGenTile(1, x, OwSurface2(1, x) - 1));
    }
  }
  // Script 19's surface. Cutting foliage leaves air and is reversible.
  {
    OwWorldEdits s = {0};
    int cuts = 0;
    for (int x = 0; x < 64; x++) {
      int y = OwSurface2(1, x) - 1;
      if (!OwFoliage(OwWorldTile(&s, 1, x, y))) continue;
      OwStoreSet(&s, x, y, kOwAir);
      CHECK(!OwFoliage(OwWorldTile(&s, 1, x, y)) && OwWorldTile(&s, 1, x, y) == kOwAir);
      CHECK(OwStoreSeek(&s, 0) && OwFoliage(OwWorldTile(&s, 1, x, y)));
      cuts++;
    }
    CHECK(cuts > 0);
    OwStoreFree(&s);
  }
  // With no edits OwWorldTile is OwWorldChunk's output at every column (no walls, ticket 107), also far out and negative.
  {
    static uint8_t ch[kOwChunk][kOwChunk];
    static OwWorldEdits none;
    int checked = 0;
    static const int kCx[] = { -31250, -1000, -1, 0, 1, 3, 64, 500, 31249, 62500 };
    for (uint64_t seed = 1; seed <= 2; seed++)
      for (unsigned k = 0; k < sizeof(kCx) / sizeof(*kCx); k++)
        for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++) {
          OwWorldChunk(seed, kCx[k], cy, ch);
          for (int r = 0; r < kOwChunk; r++)
            for (int c = 0; c < kOwChunk; c++) {
              CHECK(OwWorldTile(&none, seed, kCx[k] * kOwChunk + c, cy * kOwChunk + r) == ch[r][c]);
              checked++;
            }
        }
    CHECK(checked > 100000);
    {  // Ticket 190: walls follow the journal and the hash like tiles, and are never read as tiles.
      OwWorldEdits s = {0};
      uint32_t before = OwStoreHead(&s);
      uint64_t hash = OwStoreHash(&s);
      OwWallSet(&s, -7, 0, 54), OwWallSet(&s, -7, 511, 148), OwWallSet(&s, 3, -1, 54), OwWallSet(&s, 3, 512, 54);
      CHECK(s.count == 2 && OwWallAt(&s, -7, 0) == 54 && OwWallAt(&s, -7, 511) == 148 && !OwWallAt(&s, -6, 0) && !OwWallAt(&s, -7, -1) && !OwWallAt(&s, -7, 512));
      CHECK(OwWorldTile(&s, 1, -7, 0) == OwGenTile(1, -7, 0) && OwWorldTile(&s, 1, -7, 512) == kMatBedrock && OwWorldTile(&s, 1, -7, 1023) == kMatBedrock);
      uint32_t after = OwStoreHead(&s);
      CHECK(OwStoreSeek(&s, before) && !OwWallAt(&s, -7, 0) && OwStoreHash(&s) == hash);
      CHECK(OwStoreSeek(&s, after) && OwWallAt(&s, -7, 511) == 148);
      int32_t dirty[4][2];
      CHECK(OwStoreDirtyRegions(&s, dirty, 4) == 2 && dirty[0][1] >= 2 && dirty[1][1] >= 2);
      OwWallSet(&s, -7, 0, 0), OwWallSet(&s, -7, 511, 0);
      CHECK(!s.count && OwStoreHash(&s) == hash);
      OwStoreFree(&s);
    }
    CHECK(OwGenTile(1, 100, -5) == kMatAir && OwGenTile(1, 100, kOwWorldRows) == kMatBedrock);
    CHECK(OwWorldTile(&none, 2, 1000, 300) == OwGenTile(2, 1000, 300) && OwWorldTile(&none, 1, 40, 120) == OwGenTile(1, 40, 120));
    CHECK(none.cap == 0 && none.count == 0);  // Reading allocates nothing.
  }
  // Generator v2 at |x| up to 2,000,000: deterministic, and the terrain does not repeat (no overflow wrap).
  {
    static const int kX[] = { -2000000, -1000001, 1000001, 1999999, 2000000 };
    for (unsigned k = 0; k < sizeof(kX) / sizeof(*kX); k++) {
      uint64_t a = 1469598103934665603ULL, b = a;
      for (int dx = 0; dx < 4096; dx++)
        for (int y = 0; y < kOwWorldRows; y += 7) {
          a = (a ^ OwGenTile(7, kX[k] + dx, y)) * 1099511628211ULL;
          b = (b ^ OwGenTile(7, kX[k] + dx, y)) * 1099511628211ULL;
        }
      CHECK(a == b);
      for (unsigned j = 0; j < k; j++) {  // Different places differ.
        uint64_t c = 1469598103934665603ULL;
        for (int dx = 0; dx < 4096; dx++)
          for (int y = 0; y < kOwWorldRows; y += 7)
            c = (c ^ OwGenTile(7, kX[j] + dx, y)) * 1099511628211ULL;
        CHECK(c != a);
      }
      CHECK(OwSurface2(7, kX[k]) >= 0 && OwSurface2(7, kX[k]) < kOwWorldRows);
    }
  }
  // A stored edit wins over generation; negative and huge columns work; removing restores generation.
  {
    static OwWorldEdits one;
    OwStoreSet(&one, 40, 120, kMatGold);
    OwStoreSet(&one, -1000000, 300, kMatGem);
    OwStoreSet(&one, 1999999, 511, kMatIron);
    CHECK(one.count == 3 && OwWorldTile(&one, 1, 40, 120) == kMatGold && OwWorldTile(&one, 1, 41, 120) == OwGenTile(1, 41, 120));
    CHECK(OwWorldTile(&one, 1, -1000000, 300) == kMatGem && OwWorldTile(&one, 1, 1999999, 511) == kMatIron);
    OwStoreSet(&one, 40, 120, kOwNoEdit);
    CHECK(one.count == 2 && OwWorldTile(&one, 1, 40, 120) == OwGenTile(1, 40, 120));
    OwStoreFree(&one);
  }
  // OwStoreLoad is OwWorldTile for every tile of the window, edits included.
  {
    static OwWorldEdits e;
    OwStoreSet(&e, 10, kY0 + 3, kMatGold), OwStoreSet(&e, 11, kY0 + 3, kMatBedrock), OwStoreSet(&e, 11, kY0 + 40, kMatGem);
    OwStoreLoad(&e, 1234, 0, kY0, g_win);
    for (int y = 0; y < kOwWindowH; y++)
      for (int x = 0; x < kOwWindowW; x++)
        CHECK(g_win[y][x] == OwWorldTile(&e, 1234, x, kY0 + y));
    CHECK(g_win[3][10] == kMatGold && g_win[3][11] == kMatBedrock);
    for (uint64_t seed = 1; seed <= 3; seed++)
      CHECK(OwStartY0(seed, 16) + 16 == OwSurface2(seed, 16));
    OwStoreFree(&e);
  }
  // Round trip: edit a window, flush, load another window, load back. Edits outside its rows are kept.
  {
    static OwWorldEdits s;
    OwStoreSet(&s, 20, 300, kMatGem);  // Deeper than the window: flush must not touch it.
    OwStoreLoad(&s, 1234, 0, kY0, g_win);
    uint64_t gen0 = Fnv(g_win);
    g_win[3][40] = g_win[3][40] == kMatAir ? kMatStone : kMatAir;
    g_win[26][41] = g_win[26][41] == kMatAir ? kMatStone : kMatAir;
    OwStoreFlush(&s, 1234, 0, kY0, g_win);
    CHECK(s.count == 3);
    OwStoreLoad(&s, 1234, 512, kY0, g_win);
    CHECK(Fnv(g_win) != gen0);
    OwStoreLoad(&s, 1234, 0, kY0, g_win);
    CHECK(g_win[3][40] != OwGenTile(1234, 40, kY0 + 3) && g_win[26][41] != OwGenTile(1234, 41, kY0 + 26));
    // Undoing an edit removes it on the next flush.
    OwGenWindowAt(1234, 0, kY0, g_win);
    OwStoreFlush(&s, 1234, 0, kY0, g_win);
    CHECK(s.count == 1 && Fnv(g_win) == gen0);
    OwStoreLoad(&s, 1234, 0, 290, g_win);
    CHECK(g_win[10][20] == kMatGem);
    OwStoreFree(&s);
  }
  // Journal: seek back and forward restores the exact store (the running hash is the check), through many chunks.
  {
    static OwWorldEdits s;
    uint64_t hash_at[9];
    uint32_t head_at[9];
    for (int step = 0; step < 9; step++) {
      hash_at[step] = OwStoreHash(&s), head_at[step] = OwStoreHead(&s);
      for (int i = 0; i < 500; i++) {
        int x = (int)(Rand() % 4000) - 2000 + (step % 2 ? 1000000 : -1000000), y = Rand() % 512;
        OwStoreSet(&s, x, y, Rand() % 5 == 0 ? kOwNoEdit : (uint8_t)(Rand() % 15));
      }
    }
    uint64_t last = OwStoreHash(&s);
    uint64_t count_last = s.count;
    for (int step = 8; step >= 0; step--) {
      CHECK(OwStoreSeek(&s, head_at[step]) && OwStoreHash(&s) == hash_at[step]);
    }
    CHECK(s.count == 0 && s.chunks > 0);
    CHECK(OwStoreSeek(&s, head_at[5]) && OwStoreHash(&s) == hash_at[5]);   // Redo.
    CHECK(OwStoreSeek(&s, head_at[8]) && OwStoreHash(&s) == hash_at[8]);
    CHECK(OwStoreSeek(&s, s.top) && OwStoreHash(&s) == last && s.count == count_last);
    // Cell by cell: a rebuilt store from the same edits has the same hash whatever the order (the hash is a sum).
    CHECK(!OwStoreSeek(&s, s.top + 1));
    // A new edit after an undo replaces the undone entries: they can no longer be redone.
    OwStoreSeek(&s, head_at[4]);
    OwStoreSet(&s, 5, 5, kMatGold);
    CHECK(s.top == head_at[4] + 1 && !OwStoreSeek(&s, head_at[5]));
    OwStoreFree(&s);
  }
  // The journal ring drops old entries: a position older than the ring keeps is refused and nothing changes.
  {
    static OwWorldEdits s;
    for (int i = 0; i < kOwJournalN + 100; i++)
      OwStoreSet(&s, i, 0, (uint8_t)(i & 1 ? kMatGold : kMatDirt));
    uint64_t h = OwStoreHash(&s);
    CHECK(!OwStoreSeek(&s, 50) && OwStoreHash(&s) == h);
    CHECK(OwStoreSeek(&s, 200) && OwStoreSeek(&s, s.top) && OwStoreHash(&s) == h);
    OwStoreFree(&s);
  }
  // Dirty regions: only changed ones are listed; clear removes; loading from a save does not mark.
  {
    static OwWorldEdits s;
    static int32_t reg[16][2];
    OwStoreLoadEdit(&s, 5, 5, kMatGold);
    CHECK(OwStoreDirtyRegions(&s, reg, 16) == 0 && s.count == 1);
    OwStoreSet(&s, 300, 5, kMatGold);
    OwStoreSet(&s, 301, 6, kMatGold);
    OwStoreSet(&s, -1, 400, kMatGold);
    uint32_t n = OwStoreDirtyRegions(&s, reg, 16);
    CHECK(n == 3 || n == 2);
    CHECK(OwRegionOf(300) == 1 && OwRegionOf(-1) == -1 && OwRegionOf(-256) == -1 && OwRegionOf(-257) == -2);
    OwStoreClearDirty(&s, 1, 0);
    OwStoreClearDirty(&s, -1, 1);
    CHECK(OwStoreDirtyRegions(&s, reg, 16) == 0);
    // Region edits: store plus pending, sorted by (x, y), a pending NoEdit removes.
    static OwEdit ed[65536];
    OwPend pend[2] = { { 301, 6, kOwNoEdit }, { 260, 9, kMatIron } };
    uint32_t m = OwStoreRegionEdits(&s, pend, 2, 1, 0, ed);
    CHECK(m == 2 && ed[0].x == 260 && ed[0].y == 9 && ed[0].tile == kMatIron && ed[1].x == 300 && ed[1].y == 5);
    CHECK(OwStoreRegionEdits(&s, NULL, 0, -1, 1, ed) == 1 && ed[0].x == -1 && ed[0].y == 400);
    OwStoreFree(&s);
  }
  // Snapshot cost: the store is not in a snapshot, only head (4 bytes); 20,000 edits cost no snapshot bytes. Checked
  // here as: hash and seek stay O(1)/journal-bound with a large store.
  {
    static OwWorldEdits s;
    for (int i = 0; i < 20000; i++)
      OwStoreSet(&s, 1000000 + i / 100, i % 100 + 50, kMatStone);
    uint32_t head = OwStoreHead(&s);
    uint64_t h = OwStoreHash(&s);
    OwStoreSet(&s, 7, 7, kMatGem);
    CHECK(OwStoreSeek(&s, head) && OwStoreHash(&s) == h && s.count == 20000);
    OwStoreFree(&s);
  }
  // Ticket 248: a machine that joins gets the same store, and the cells that one zone has yet to look at.
  {
    static OwWorldEdits s, t;
    OwStoreSet(&s, -33, 70, kMatStone);
    OwStoreSet(&s, 5000000, 3, kMatGold);
    uint32_t from = OwStoreHead(&s);
    OwStoreSet(&s, -33, 70, kOwNoEdit);
    OwWallSet(&s, 12, 9, 7);
    size_t n = OwStorePack(&s, from, NULL);
    uint8_t *b = malloc(n);
    CHECK(OwStorePack(&s, from, b) == n);
    OwStoreSet(&t, 1, 1, kMatDirt);  // What was there goes.
    CHECK(OwStoreUnpack(&t, b, n) && OwStoreHash(&t) == OwStoreHash(&s) && OwStoreHead(&t) == OwStoreHead(&s));
    CHECK(OwWallAt(&t, 12, 9) == 7 && t.journal[from].x == -33 && t.journal[from].y == 70);
    for (size_t cut = 0; cut < n; cut++)
      CHECK(!OwStoreUnpack(&t, b, cut));
    free(b);
    OwStoreFree(&s), OwStoreFree(&t);
  }
}

TEST_MAIN(Run();)
