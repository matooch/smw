#include "test.h"
#include <string.h>
#include "ow_gen2.h"
#include "ow_store.h"

static OwWorldEdits g_s;
static uint8_t g_win[kOwWindowH][kOwWindowW];

static uint64_t Fnv(const uint8_t w[kOwWindowH][kOwWindowW]) {
  uint64_t h = 0xCBF29CE484222325ULL;
  for (int y = 0; y < kOwWindowH; y++)
    for (int x = 0; x < kOwWindowW; x++)
      h = (h ^ w[y][x]) * 0x100000001B3ULL;
  return h;
}

enum { kY0 = 100 };  // A window 27 rows deep from world row 100.

static void Run(void) {
  // Ticket 102: with no edits OwWorldTile is OwGenChunk's output (inside the world's side walls), for two seeds, over
  // a spread of columns across chunk seams and every row; the walls are stone, bedrock stays bedrock.
  {
    static uint8_t ch[kOwChunk][kOwChunk];
    static OwWorldEdits none;
    int checked = 0;
    for (uint64_t seed = 1; seed <= 2; seed++)
      for (int cx = 0; cx < kOwWorldW / kOwChunk; cx += 3)
        for (int cy = 0; cy < kOwWorld2H / kOwChunk; cy++) {
          OwGenChunk(seed, cx, cy, ch);
          for (int r = 0; r < kOwChunk; r++)
            for (int c = 0; c < kOwChunk; c++) {
              int x = cx * kOwChunk + c, y = cy * kOwChunk + r;
              if (x < 2 || x >= kOwWorldW - 2) {
                CHECK(OwWorldTile(&none, seed, x, y) == (ch[r][c] == kMatBedrock ? kMatBedrock : kMatStone));
                continue;
              }
              CHECK(OwWorldTile(&none, seed, x, y) == ch[r][c]);
              checked++;
            }
        }
    CHECK(checked > 400000);
    CHECK(OwGenTile(1, 100, -5) == kMatAir && OwGenTile(1, 100, kOwWorldRows) == kMatBedrock);
    // The cache holds no state that matters: asking in another order gives the same tiles.
    CHECK(OwWorldTile(&none, 2, 1000, 300) == OwGenTile(2, 1000, 300) && OwWorldTile(&none, 1, 40, 120) == OwGenTile(1, 40, 120));
    // A stored edit wins over generation.
    static OwWorldEdits one;
    CHECK(OwStoreSet(&one, 40, 120, kMatGold) && OwWorldTile(&one, 1, 40, 120) == kMatGold && OwWorldTile(&one, 1, 41, 120) == OwGenTile(1, 41, 120));
  }
  // OwStoreLoad is OwWorldTile for every tile of the window, edits included; the start row puts the surface on row 16.
  {
    static OwWorldEdits e;
    CHECK(OwStoreSet(&e, 10, kY0 + 3, kMatGold) && OwStoreSet(&e, 11, kY0 + 3, kMatBedrock) && OwStoreSet(&e, 11, kY0 + 40, kMatGem));
    OwStoreLoad(&e, 1234, 0, kY0, g_win);
    for (int y = 0; y < kOwWindowH; y++)
      for (int x = 0; x < kOwWindowW; x++)
        CHECK(g_win[y][x] == OwWorldTile(&e, 1234, x, kY0 + y));
    CHECK(g_win[3][10] == kMatGold && g_win[3][11] == kMatBedrock);
    for (uint64_t seed = 1; seed <= 3; seed++)
      CHECK(OwStartY0(seed, 16) + 16 == OwSurface2(seed, 16));
  }
  // Insert keeps order, replace does not grow, find and range work; rows go past 255.
  {
    memset(&g_s, 0, sizeof g_s);
    CHECK(OwStoreSet(&g_s, 600, 5, 0));
    CHECK(OwStoreSet(&g_s, 10, 7, 2));
    CHECK(OwStoreSet(&g_s, 600, 2, 2));
    CHECK(OwStoreSet(&g_s, 600, 5, 2));
    CHECK(g_s.count == 3);
    CHECK(g_s.e[0].x == 10 && g_s.e[1].y == 2 && g_s.e[2].y == 5);
    CHECK(OwStoreSet(&g_s, 600, 300, 4) && g_s.count == 4 && g_s.e[3].y == 300 && g_s.e[3].pad == 0);
    uint8_t t = 9;
    CHECK(OwStoreFind(&g_s, 600, 5, &t) && t == 2);
    CHECK(OwStoreFind(&g_s, 600, 300, &t) && t == 4);
    CHECK(!OwStoreFind(&g_s, 600, 6, &t));
    uint32_t lo; uint32_t hi;
    OwStoreRange(&g_s, 512, 1024, &lo, &hi);
    CHECK(lo == 1 && hi == 4);
    OwStoreRange(&g_s, 0, 512, &lo, &hi);
    CHECK(lo == 0 && hi == 1);
  }
  // Round trip: edit a window, flush, load another window, load back. Edits outside its rows are kept.
  {
    memset(&g_s, 0, sizeof g_s);
    CHECK(OwStoreSet(&g_s, 20, 300, kMatGem));  // Deeper than the window: flush must not touch it.
    OwStoreLoad(&g_s, 1234, 0, kY0, g_win);
    uint64_t gen0 = Fnv(g_win);
    OwGenWindowAt(1234, 0, kY0, g_win);
    CHECK(Fnv(g_win) == gen0);
    g_win[3][40] = g_win[3][40] == kMatAir ? kMatStone : kMatAir;
    g_win[26][41] = g_win[26][41] == kMatAir ? kMatStone : kMatAir;
    CHECK(OwStoreFlush(&g_s, 1234, 0, kY0, g_win));
    CHECK(g_s.count == 3 && g_s.e[0].x == 20 && g_s.e[1].x == 40 && g_s.e[1].y == kY0 + 3 && g_s.e[2].x == 41);
    OwStoreLoad(&g_s, 1234, 512, kY0, g_win);
    CHECK(Fnv(g_win) != gen0);
    OwStoreLoad(&g_s, 1234, 0, kY0, g_win);
    CHECK(g_win[3][40] != OwGenTile(1234, 40, kY0 + 3) && g_win[26][41] != OwGenTile(1234, 41, kY0 + 26));
    // Undoing an edit removes it on the next flush.
    OwGenWindowAt(1234, 0, kY0, g_win);
    CHECK(OwStoreCountAfterFlush(&g_s, 1234, 0, kY0, g_win) == 1);
    CHECK(OwStoreFlush(&g_s, 1234, 0, kY0, g_win) && g_s.count == 1 && g_s.e[0].y == 300 && Fnv(g_win) == gen0);
    // A window at another row sees that edit and leaves the first window's alone.
    OwStoreLoad(&g_s, 1234, 0, 290, g_win);
    CHECK(g_win[10][20] == kMatGem);
  }
  // Cap: a flush that would overflow is refused and changes nothing; Set refuses when full.
  {
    memset(&g_s, 0, sizeof g_s);
    for (int i = 0; i < kOwMaxEdits; i++)
      CHECK(OwStoreSet(&g_s, 1024 + i / 27, i % 27, 1));
    CHECK(!OwStoreSet(&g_s, 5, 5, 1));
    CHECK(OwStoreSet(&g_s, 1024, 0, 2));  // Replacing still works.
    OwGenWindowAt(1234, 0, kY0, g_win);
    g_win[0][100] = g_win[0][100] == kMatAir ? kMatStone : kMatAir;
    CHECK(OwStoreCountAfterFlush(&g_s, 1234, 0, kY0, g_win) == kOwMaxEdits + 1);
    CHECK(!OwStoreFlush(&g_s, 1234, 0, kY0, g_win));
    CHECK(g_s.count == kOwMaxEdits);
  }
}

TEST_MAIN(Run();)
