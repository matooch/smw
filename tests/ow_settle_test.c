#include "test.h"
#include "ow_npc.h"
#include "ow_settle.h"

static int Days(OwSettle *s, int count, unsigned claimed, OwSettleWhy why, int days) {
  int came = 0;
  for (int d = 1; d <= days; d++) came += OwSettleMorning(s, count, claimed, why, d);
  return came;
}

static void Run(void) {
  CHECK(OwSettleStart(3) == 0x5 && OwSettleStart(4) == 0xc && OwSettleStart(5) == 0xc);
  // With nothing done, one every third day: everybody is there after 3 days a head.
  for (int count = 3; count <= 5; count++) {
    OwSettle s = {.here = (uint8_t)OwSettleStart(count)};
    int missing = count - 2;
    CHECK(!OwSettleMorning(&s, count, 0, (OwSettleWhy){0}, 1) && !OwSettleMorning(&s, count, 0, (OwSettleWhy){0}, 2));
    CHECK(Days(&s, count, 0, (OwSettleWhy){0}, 3 * missing) == missing && s.here == (1 << count) - 1);
  }
  // Quests bring the trader at once, the smith at three; a bench brings the smith too.
  OwSettle s = {.here = 0xc};
  CHECK(OwSettleMorning(&s, 5, 0, (OwSettleWhy){.quests = 1}, 1) && s.news == 1);
  CHECK(!OwSettleMorning(&s, 5, 0, (OwSettleWhy){.quests = 3}, 1));  // One a day.
  CHECK(!OwSettleMorning(&s, 5, 0, (OwSettleWhy){.quests = 2}, 2));
  CHECK(OwSettleMorning(&s, 5, 0, (OwSettleWhy){.quests = 3}, 2) && s.news == 2);
  CHECK(!OwSettleMorning(&s, 5, 0, (OwSettleWhy){0}, 3) && OwSettleMorning(&s, 5, 0, (OwSettleWhy){.key = true}, 3) && s.news == 5);
  s = (OwSettle){.here = 0xc};
  CHECK(OwSettleMorning(&s, 5, 0, (OwSettleWhy){.station = true}, 1) && s.news == 2);
  // Nobody comes the day after a death.
  s = (OwSettle){.here = 0xc};
  CHECK(!OwSettleMorning(&s, 5, 0, (OwSettleWhy){.quests = 9, .died = true}, 9) && s.here == 0xc);
  // A player has the trader's house: the trader takes another and stays a trader.
  s = (OwSettle){.here = 0xc};
  CHECK(OwSettleMorning(&s, 5, 1, (OwSettleWhy){.quests = 1}, 1) && s.here == 0x1c && OwSettleRole(&s, 4) == kNpcTrader);
  CHECK(Days(&s, 5, 1, (OwSettleWhy){.quests = 9, .key = true}, 9) == 1 && s.here == 0x1e);  // Only the smith is left.
  CHECK(OwSettleRole(&s, 1) == kNpcSmith && OwSettleRole(&s, 2) == kNpcGuide);
  s = (OwSettle){.here = 0xc};
  CHECK(!OwSettleMorning(&s, 4, 1, (OwSettleWhy){.quests = 1}, 1));  // No other house free.
  // Other villages: about half near, all far out, never fewer than 2, the trader from 800.
  for (int count = 3; count <= 5; count++)
    for (int left = -3000; left < 3000; left += 137) {
      int last = 0;
      for (int d = 0; d <= 2000; d += 50) {
        int mask = OwSettleDistant(1234, left, count, d), n = 0;
        for (int i = 0; i < count; i++) n += mask >> i & 1;
        CHECK(n >= 2 && n >= last && !(mask >> count) && (d < 800 || mask & 1) && (d < 1500 || n == count) && (d > 500 || n == (count + 1) / 2));
        last = n;
      }
    }
}
TEST_MAIN(Run())
