#include "test.h"
#include "ow_panes.h"

int main(void) {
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
