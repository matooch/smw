#include "test.h"
#include "ow_belt.h"

static void Layout(int width, int count) {
  for (int seat = 0; seat < count; seat++) {
    for (int focus = 0; focus < 8; focus++) {
      OwBelt b = OwBeltLayout(width, count, seat, focus);
      for (int i = 0; i < 8; i++) {
        OwHudRect r = OwBeltCell(b, i);
        CHECK(r.x >= (256-width)/2 && r.x+r.w <= (256+width)/2);
        CHECK(r.y == b.y - (focus == i ? 2 : 0));
        CHECK(OwBeltHit(b, r.x, r.y) == i+1);
        CHECK(OwBeltHit(b, r.x+r.w-1, r.y+r.h-1) == i+1);
        CHECK(!OwBeltHit(b, r.x+r.w, r.y));
        CHECK(!OwBeltHit(b, r.x, r.y+r.h));
        CHECK(!OwBeltHit(b, r.x, r.y-1));
        for (int j = 0; j < seat; j++)
          for (int k = 0; k < 8; k++)
            CHECK(!OwHudOverlap(r, OwBeltCell(OwBeltLayout(width, count, j, k), k)));
      }
      CHECK(OwBeltStep(focus, 1) == (focus+1)%8+1);
      CHECK(OwBeltStep(focus, -17) == (focus+7)%8+1);
    }
  }
}

TEST_MAIN(
  for (int n = 1; n <= 4; n++) {
    Layout(256, n);
    Layout(398, n);
  }
  CHECK(!OwBeltHit((OwBelt){0}, 0, 0));
)
