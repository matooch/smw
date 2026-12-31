#include "test.h"
#include "ow_panes.h"

int main(void) {
  // Moving the shared simulation camera must leave the local avatar
  // under the same screen pixel, including after a zone change.
  for (int dx = -96; dx <= 96; dx++) {
    OwPane view = OwFollowCrop(256, 100, 600, 128, 300 + dx, 112 - dx);
    CHECK(view.x + 128 == 300 + dx && view.y + 112 == 112 - dx);
    view.x -= 172;
    int x, y;
    OwPaneToScreen(view, 256, 128, 112, &x, &y);
    CHECK(x == 128 + dx && y == 112 - dx);
  }
  // A player who walks while the shared camera stands still sees the sky pass at half his speed, without a jump
  // when the camera catches up.
  for (int camera = 990; camera < 1010; camera++) {
    for (int moved = -40; moved <= 40; moved++) {
      int seen = (camera >> 1) + OwViewScroll(camera, moved, 2, false) + moved;
      CHECK(seen == (camera + moved) >> 1);
      CHECK((camera >> 5) + OwViewScroll(camera, moved, 3, true) + moved == (camera + moved) >> 5);
      CHECK(OwViewScroll(camera, moved, 1, true) == 0 && OwViewScroll(camera, moved, 0, true) == -moved);
    }
  }
  for (int pct = 50; pct <= 100; pct++) {
    OwPane a = OwFollowCrop(256, pct, 600, 128, -100, -100);
    OwPane b = OwFollowCrop(256, pct, 600, 128, 700, 500);
    CHECK(a.x == 0 && a.y == -128);
    CHECK(b.x + b.w == 600 && b.y + b.h == 352);
    CHECK(a.w == b.w && a.h == b.h);
  }
  const int widths[] = {256, 398, 524};
  for (int i = 0; i < 3; i++) {
    int w = widths[i];
    for (int n = 1; n <= 4; n++) {
      int area = 0;
      for (int p = 0; p < n; p++) {
        OwPane a = OwPaneFor(n, p, w, 224);
        CHECK(a.x >= 0 && a.x + a.w <= 2 * w && a.y >= 0 && a.y + a.h <= 448);
        CHECK(a.x == ((n == 3 ? p == 2 : n == 4 && (p & 1)) ? w : 0));
        CHECK(a.y == ((n == 4 ? p >= 2 : p > 0) ? 224 : 0));
        area += a.w * a.h;
        for (int q = 0; q < p; q++) {
          OwPane b = OwPaneFor(n, q, w, 224);
          CHECK(b.y + b.h <= a.y || b.x + b.w <= a.x);
        }
        if (n == 1) continue;
        int left = a.x / 2 - (w - 256) / 2, top = a.y / 2;
        for (int dy = -1; dy <= a.h / 2; dy++) {
          for (int dx = -1; dx <= a.w / 2; dx++) {
            int x = left + dx, y = top + dy;
            bool inside = dx >= 0 && dx < a.w / 2 && dy >= 0 && dy < a.h / 2;
            CHECK(OwPanePointer(a, w, &x, &y) == inside);
            if (!inside) continue;
            CHECK(x == 2 * dx - (a.w - 256) / 2 && y == 2 * dy);
            OwPane crop = OwPaneCrop(a, 600, 112, 220, 84);
            crop.x -= 172;
            int sx, sy;
            OwPaneToScreen(crop, a.w, x, y, &sx, &sy);
            CHECK(sx == crop.x + (4 * dx + 1) * crop.w / (2 * a.w));
            CHECK(sy == crop.y + (4 * dy + 1) * crop.h / (2 * a.h));
            CHECK(OwPaneEdge(sx, crop.x, crop.w, a.w) <= 2 * dx);
            CHECK(OwPaneEdge(sy, crop.y, crop.h, a.h) <= 2 * dy);
          }
        }
        for (int d = -400; d <= 400; d += 20) {
          OwPane c = OwPaneCrop(a, 600, 16, 300 + d, 112 + d);
          CHECK(c.x >= 0 && c.x + c.w <= 600 && c.y >= -16 && c.y + c.h <= 240);
          CHECK(c.h >= 160 && c.w <= 600);
          if (a.w == w) CHECK(c.w == w && c.h == 224);
          if (d == 20 && a.w == w) CHECK(c.x + c.w / 2 == 320 && c.y == 16);
        }
      }
      CHECK(area == 2 * w * 448);
    }
  }
  if (!g_fail) puts("ok");
  return g_fail != 0;
}
