#include "ow_armor.h"
#include <string.h>

#define INKS(a, b, c, d, e, f, g, h, i) (1 << a | 1 << b | 1 << c | 1 << d | 1 << e | 1 << f | 1 << g | 1 << h | 1 << i)
typedef struct Head { uint16_t hat, line, spot, cloth; uint8_t deep[2], arms, plume, plume_dark; } Head;
static const Head kHeads[] = {
  [kArmorMario] = {INKS(8, 9, 13, 8, 8, 8, 8, 8, 8), 1 << 8, 0, 1 << 9 | 1 << 13, {8, 9}, 7, 9, 13},
  [kArmorToad] = {INKS(1, 6, 7, 8, 10, 11, 13, 14, 15), 1 << 6 | 1 << 13, 1 << 7 | 1 << 11, 1 << 7 | 1 << 11, {10, 12}, 7, 7, 11},
  [kArmorToadette] = {INKS(6, 7, 8, 9, 11, 6, 6, 6, 6), 1 << 6 | 1 << 13, 1 << 9 | 1 << 11, INKS(7, 8, 11, 13, 7, 7, 7, 7, 7), {10, 12}, 5, 7, 8},
};
enum { kBadge = 1 << 1 | 1 << 4 | 1 << 5 };

// Outline, shade, metal, light, shine.
static const uint32_t kMetal[kArmorTiers][5] = {
  {0x161222, 0x813536, 0xcf6335, 0xffad64, 0xfff1b4}, {0x101018, 0x33343f, 0x5a5c68, 0x8c8f9c, 0xd0d3dc},
  {0x181c2c, 0x5a6480, 0x98a6be, 0xd6e0ec, 0xffffff}, {0x251224, 0xa34d0f, 0xe9990c, 0xffe547, 0xffffcd},
  {0x140d27, 0x38205d, 0x7839be, 0xd477ff, 0xfff1ff},
};
static const char *const kCrest[kArmorTiers][4] = {  // The last row lies on the hat's top line. p, q: the player's color.
  {".###.", "#l*m#"},
  {".#####.", "#l*lms#"},
  {"..####.", ".#pppq#", "#ppqq##", "##l*m#."},
  {".#..#..#.", "#*##*##l#", "#l*lllmm#"},
  {".#.....#.", "#*#...#l#", "#l*###lm#", ".#l*lmms#"},
};

static bool In(int x, int y) { return (unsigned)x < kArmorSize && (unsigned)y < kArmorSize; }
static int Min(int a, int b) { return a < b ? a : b; }
static int Max(int a, int b) { return a > b ? a : b; }

typedef uint8_t Mask[kArmorSize][kArmorSize];

// Every patch of three or more pixels in the hat's colors, not lower than the head.
static int FindHat(const OwArmorPic *pic, const Head *h, bool big, Mask hat) {
  static const int8_t step[4][2] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
  int top = -1;
  for (int y = 0; y < kArmorSize && top < 0; y++)
    for (int x = 0; x < kArmorSize; x++)
      if (pic->ink[y][x] != 1 && h->hat >> pic->ink[y][x] & 1) top = y;
  if (top < 0) return -1;
  int end = Min(top + h->deep[big], kArmorSize);
  uint16_t todo[kArmorSize * kArmorSize];
  Mask seen = {{0}};
  for (int y = top; y < end; y++)
    for (int x = 0; x < kArmorSize; x++) {
      if (seen[y][x] || !(h->hat >> pic->ink[y][x] & 1)) continue;
      int n = 1;
      todo[0] = y * kArmorSize + x, seen[y][x] = 1;
      for (int i = 0; i < n; i++)
        for (int k = 0; k < 4; k++) {
          int u = todo[i] % kArmorSize + step[k][0], v = todo[i] / kArmorSize + step[k][1];
          if (!In(u, v) || v >= end || seen[v][u] || !(h->hat >> pic->ink[v][u] & 1)) continue;
          seen[v][u] = 1, todo[n++] = v * kArmorSize + u;
        }
      for (int i = 0; i < n && n >= 3; i++) hat[todo[i] / kArmorSize][todo[i] % kArmorSize] = 1;
    }
  for (int pass = 0; !h->spot && pass < 3; pass++)  // The badge is inside.
    for (int y = top; y < end; y++)
      for (int x = 1; x < kArmorSize - 1; x++)
        if (!hat[y][x] && kBadge >> pic->ink[y][x] & 1 &&
            hat[y][x - 1] + hat[y][x + 1] + (y ? hat[y - 1][x] : 0) + (y + 1 < kArmorSize ? hat[y + 1][x] : 0) >= 2)
          hat[y][x] = 1;
  return top;
}

static void Helm(OwArmorPic *pic, const Head *h, Mask hat, int top, int tier, const uint32_t metal[5], const uint32_t colors[16]) {
  int x0 = kArmorSize, x1 = -1, y0 = kArmorSize, y1 = -1;
  for (int y = 0; y < kArmorSize; y++)
    for (int x = 0; x < kArmorSize; x++)
      if (hat[y][x] && !(h->line >> pic->ink[y][x] & 1)) x0 = Min(x0, x), x1 = Max(x1, x), y0 = Min(y0, y), y1 = Max(y1, y);
  if (x1 < 0) return;
  float cx = x0 + (x1 - x0) * .36f, cy = y0 + (y1 - y0) * .2f, w = Max(1, x1 - x0), t = Max(1, y1 - y0);
  for (int y = 0; y < kArmorSize; y++)
    for (int x = 0; x < kArmorSize; x++) {
      int ink = pic->ink[y][x];
      if (hat[y][x]) {
        float dx = (x - cx) / w, dy = (y - cy) / t, d = dx * dx + dy * dy;
        uint32_t c = metal[d < .022f ? 4 : d < .16f ? 3 : d < .5f ? 2 : 1];
        if (h->line >> ink & 1) c = metal[0];
        else if (!h->spot && kBadge >> ink & 1) c = colors[h->plume];
        else if (h->spot >> ink & 1) c = colors[h == &kHeads[kArmorToadette] ? (ink == 9 ? 7 : 8) : ink];
        pic->rgb[y][x] = 0xff000000 | c;
      } else if (!h->spot && ink == 2 && y && y < top + 9 && hat[y - 1][x]) {
        pic->rgb[y][x] = 0xff000000 | metal[x < cx + 4 ? 3 : 2];  // A brow band on the visor.
      }
    }
  int up = 0, left = kArmorSize, right = -1, n = 0, rows = 0;
  while (!memchr(hat[up], 1, kArmorSize)) up++;
  for (int x = 0; x < kArmorSize; x++)
    if (hat[up][x]) left = Min(left, x), right = x, n++;
  if (up > top + 1 || n < 3) return;
  const char *const *art = kCrest[tier];
  while (rows < 4 && art[rows]) rows++;
  int wide = (int)strlen(art[0]);
  for (int r = 0; r < rows; r++)
    for (int c = 0; c < wide; c++) {
      int x = (left + right) / 2 - wide / 2 + c, y = up - rows + 1 + r, ch = art[r][c];
      if (ch == '.' || !In(x, y) || (pic->ink[y][x] && !hat[y][x])) continue;
      pic->rgb[y][x] = 0xff000000 | (ch == 'p' ? colors[h->plume] : ch == 'q' ? colors[h->plume_dark] : metal[strchr("#sml*", ch) - "#sml*"]);
    }
}

static void Vest(OwArmorPic *pic, const Head *h, Mask hat, const uint32_t metal[5]) {
  int sum = 0, n = 0, low = 0;
  for (int y = 0; y < kArmorSize; y++)
    for (int x = 0; x < kArmorSize; x++)
      if (hat[y][x]) sum += x, n++, low = y;
  int from = Max(0, (sum + n - 1) / n - h->arms), to = Min(kArmorSize - 1, sum / n + h->arms), ax = kArmorSize, ay = kArmorSize;
#define CLOTH(x, y) (!hat[y][x] && h->cloth >> pic->ink[y][x] & 1)
  for (int y = low + 1; y < kArmorSize; y++)
    for (int x = from; x <= to; x++)
      if (CLOTH(x, y)) ax = Min(ax, x), ay = Min(ay, y);
  for (int y = low + 1; y < kArmorSize; y++)
    for (int x = from; x <= to; x++)
      if (CLOTH(x, y)) {
        float d = (x - ax) * .7f + (y - ay);
        pic->rgb[y][x] = 0xff000000 | metal[pic->ink[y][x] == 9 && d < 2 ? 4 : d < 4 ? 3 : d < 8 ? 2 : 1];
      }
#undef CLOTH
}

// The metal of a tier. The shine stays, so that gold is still gold.
static void Tinted(uint32_t out[5], int tier, uint32_t tint) {
  static const int part[5] = {0, 60, 55, 25, 0};  // Percent.
  for (int i = 0; i < 5; i++) {
    out[i] = 0;
    for (int s = 0; s < 24; s += 8)
      out[i] |= ((kMetal[tier][i] >> s & 255) * (100 - (tint ? part[i] : 0)) + (tint >> s & 255) * (i == 1 ? 6 : 10) / 10 * (tint ? part[i] : 0)) / 100 << s;
  }
}

void OwArmorDress(OwArmorPic *pic, int head, bool big, int helm, int vest, const uint32_t colors[16], uint32_t tint) {
  const Head *h = &kHeads[head];
  Mask hat = {{0}};
  memset(pic->rgb, 0, sizeof(pic->rgb));
  int top = FindHat(pic, h, big, hat);
  bool any = false;
  for (int y = 0; y < kArmorSize; y++) any |= memchr(hat[y], 1, kArmorSize) != NULL;
  if (top < 0 || !any) return;
  uint32_t metal[5];
  if (helm) Tinted(metal, helm - 1, tint), Helm(pic, h, hat, top, helm - 1, metal, colors);
  if (vest) Tinted(metal, vest - 1, tint), Vest(pic, h, hat, metal);
}
