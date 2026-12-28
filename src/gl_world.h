#ifndef GL_WORLD_H
#define GL_WORLD_H
#include <stdbool.h>
#include <stdint.h>
#include "ow_tint.h"

// The PPU supplies native pixels and the CPU supplies tile-centre light levels.
// No simulation state or graphics API types cross this interface.
enum { kWorldLightWidth = 80, kWorldLightHeight = 34 };

typedef struct GlWorld {
  int scanline, above, below, margin, width, height;
  const void *pixels, *top, *bottom;
  double left, y, dx, dy;
  int light_x, light_y, step_x, step_y;
  OwTint ambient;
  int cols, lines, stride;
  const uint16_t *warm, *cold;
} GlWorld;

bool GlWorldReady(void);
void GlWorldCompose(const GlWorld *view, bool capture);
#endif
