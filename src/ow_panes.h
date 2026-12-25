#ifndef OW_PANES_H
#define OW_PANES_H

// Destinations on the 2x canvas. Player numbers, unlike zone slots, never change.
typedef struct OwPane { int x, y, w, h; } OwPane;

static inline OwPane OwPaneFor(int players, int player, int width, int height) {
  if (players == 1) return (OwPane){0, 0, width * 2, height * 2};
  if (players == 2 || (players == 3 && !player))
    return (OwPane){0, player * height, width * 2, height};
  int corner = players == 3 ? player + 1 : player;
  return (OwPane){(corner & 1) * width, (corner >> 1) * height, width, height};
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
#endif
