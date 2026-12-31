#ifndef OW_PANES_H
#define OW_PANES_H
#include <stdbool.h>

// Destinations on the 2x canvas. Player numbers, unlike zone slots, never change.
typedef struct OwPane { int x, y, w, h; } OwPane;

static inline OwPane OwPaneFor(int players, int player, int width, int height) {
  if (players == 1) return (OwPane){0, 0, width * 2, height * 2};
  if (players == 2 || (players == 3 && !player))
    return (OwPane){0, player * height, width * 2, height};
  int corner = players == 3 ? player + 1 : player;
  return (OwPane){(corner & 1) * width, (corner >> 1) * height, width, height};
}

// Full-screen online view, in PPU buffer coordinates. Keep the simulation
// camera identical across peers even while they share a zone.
static inline OwPane OwFollowCrop(int width, int pct, int buffer, int rows, int cx, int cy) {
  int w = (width * 100 + pct / 2) / pct, h = (22400 + pct / 2) / pct;
  if (w > buffer) w = buffer;
  int x = cx - w / 2, y = cy - h / 2;
  if (x < 0) x = 0;
  if (x > buffer - w) x = buffer - w;
  if (y < -rows) y = -rows;
  if (y > 224 + rows - h) y = 224 + rows - h;
  return (OwPane){x, y, w, h};
}

// What a layer that scrolls with the camera must add so that it goes with the view instead.
static inline int OwViewScroll(int camera, int moved, int setting, bool vertical) {
  int shift = setting == 1 ? 0 : setting == 2 || !vertical ? 1 : 5;  // As HandleStandardLevelCameraScroll does.
  return setting ? ((camera + moved) >> shift) - (camera >> shift) - moved : -moved;
}

// Crop in PPU pixels. A half uses the widest picture that fits, with at
// least ten tiles vertically. A quarter keeps native resolution.
static inline OwPane OwPaneCrop(OwPane dst, int buffer, int rows, int cx, int cy) {
  int w = dst.w < buffer ? dst.w : buffer;
  int h = (dst.h * w + dst.w / 2) / dst.w;
  if (h < 160) h = 160;
  int x = cx - w / 2, y = cy - h / 2;
  if (x < 0) x = 0;
  if (x > buffer - w) x = buffer - w;
  if (y < -rows) y = -rows;
  if (y > dst.h + rows - h) y = dst.h + rows - h;
  return (OwPane){x, y, w, h};
}
// SDL reports logical pixels on the centred 1x canvas. Split HUDs
// use the destination's actual pixels, centred on their own 256-wide screen.
static inline bool OwPanePointer(OwPane dst, int width, int *x, int *y) {
  int px = 2 * (*x + (width - 256) / 2) - dst.x, py = 2 * *y - dst.y;
  if (px < 0 || px >= dst.w || py < 0 || py >= dst.h) return false;
  *x = px - (dst.w - 256) / 2;
  *y = py;
  return true;
}

// The crop here is relative to the native screen (without the PPU margin).
// Use pixel centres for picking, edges for drawing. Half panes may stretch
// differently in X and Y when the minimum crop height applies.
static inline void OwPaneToScreen(OwPane crop, int width, int x, int y, int *sx, int *sy) {
  *sx = crop.x + ((2 * x + width - 255) * crop.w) / (2 * width);
  *sy = crop.y + ((2 * y + 1) * crop.h) / (2 * 224);
}

static inline int OwPaneEdge(int pos, int origin, int extent, int size) {
  int d = (pos - origin) * size;
  return d < 0 ? -1 - ((-1 - d) / extent) : d / extent;
}
#endif
