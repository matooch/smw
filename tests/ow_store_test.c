#include "test.h"
#include <string.h>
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

TEST_MAIN(
  // Column x is the same whichever window makes it; x0 = 0 differs from x0 = 512.
  {
    static uint8_t a[kOwWindowH][kOwWindowW]; static uint8_t b[kOwWindowH][kOwWindowW];
    OwGenColumns(1234, 0, kOwWindowW, a);
    OwGenColumns(1234, 100, kOwWindowW, b);
    for (int y = 0; y < kOwWindowH; y++)
      for (int x = 0; x < kOwWindowW - 100; x++)
        CHECK(a[y][x + 100] == b[y][x]);
    printf("fnv x0=0   %016llx\n", (unsigned long long)Fnv(a));
    OwGenColumns(1234, 512, kOwWindowW, b);
    printf("fnv x0=512 %016llx\n", (unsigned long long)Fnv(b));
    CHECK(Fnv(a) != Fnv(b));
  }
  // Insert keeps order, replace does not grow, find and range work.
  {
    CHECK(OwStoreSet(&g_s, 600, 5, 0));
    CHECK(OwStoreSet(&g_s, 10, 7, 2));
    CHECK(OwStoreSet(&g_s, 600, 2, 2));
    CHECK(OwStoreSet(&g_s, 600, 5, 2));
    CHECK(g_s.count == 3);
    CHECK(g_s.e[0].x == 10 && g_s.e[1].y == 2 && g_s.e[2].y == 5);
    uint8_t t = 9;
    CHECK(OwStoreFind(&g_s, 600, 5, &t) && t == 2);
    CHECK(!OwStoreFind(&g_s, 600, 6, &t));
    uint32_t lo; uint32_t hi;
    OwStoreRange(&g_s, 512, 1024, &lo, &hi);
    CHECK(lo == 1 && hi == 3);
    OwStoreRange(&g_s, 0, 512, &lo, &hi);
    CHECK(lo == 0 && hi == 1);
  }
  // Round trip: edit window 0, flush, load another window, load back.
  {
    memset(&g_s, 0, sizeof g_s);
    OwStoreLoad(&g_s, 1234, 0, g_win);
    uint64_t gen0 = Fnv(g_win);
    g_win[3][40] = kOwStone;  // Air -> stone.
    g_win[26][41] = kOwAir;   // Stone -> air.
    CHECK(OwStoreFlush(&g_s, 1234, 0, g_win));
    CHECK(g_s.count == 2 && g_s.e[0].x == 40);
    OwStoreLoad(&g_s, 1234, 512, g_win);
    CHECK(Fnv(g_win) != gen0);
    OwStoreLoad(&g_s, 1234, 0, g_win);
    CHECK(g_win[3][40] == kOwStone && g_win[26][41] == kOwAir);
    // Undoing an edit removes it on the next flush.
    OwStoreLoad(&g_s, 1234, 0, g_win);
    OwGenColumns(1234, 0, kOwWindowW, g_win);
    CHECK(OwStoreCountAfterFlush(&g_s, 1234, 0, g_win) == 0);
    CHECK(OwStoreFlush(&g_s, 1234, 0, g_win) && g_s.count == 0 && Fnv(g_win) == gen0);
  }
  // Cap: a flush that would overflow is refused and changes nothing; Set refuses when full.
  {
    memset(&g_s, 0, sizeof g_s);
    for (int i = 0; i < kOwMaxEdits; i++)
      CHECK(OwStoreSet(&g_s, 1024 + i / 27, i % 27, 1));
    CHECK(!OwStoreSet(&g_s, 5, 5, 1));
    CHECK(OwStoreSet(&g_s, 1024, 0, 2));  // Replacing still works.
    OwGenColumns(1234, 0, kOwWindowW, g_win);
    g_win[0][100] = kOwStone;
    CHECK(OwStoreCountAfterFlush(&g_s, 1234, 0, g_win) == kOwMaxEdits + 1);
    CHECK(!OwStoreFlush(&g_s, 1234, 0, g_win));
    CHECK(g_s.count == kOwMaxEdits);
  }
)
