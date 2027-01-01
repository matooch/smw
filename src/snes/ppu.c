#include "ppu.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <stdbool.h>
#include <stddef.h>

#include "snes.h"
#include "snes_regs.h"


extern bool g_new_ppu;
void PpuDrawWholeLineOldPpu(Ppu *ppu, int line);
static void PpuDrawWholeLine(Ppu *ppu, uint y, uint8 *dest);

static bool ppu_evaluateSprites(Ppu* ppu, int line, bool wide, int candle_offset);
static uint32_t PpuHudColor(const Ppu *ppu, int index);
static uint16_t ppu_getVramRemap(Ppu* ppu);


Ppu* ppu_init(void) {
  return calloc(1, sizeof(Ppu));
}

void ppu_free(Ppu* ppu) {
  free(ppu);
}

void ppu_copy(Ppu *ppu, Ppu *ppu_src) {
  size_t pitch = ppu->renderPitch;
  uint8_t *renderBuffer = ppu->renderBuffer;
  uint16_t origin = ppu->renderOrigin, extra = ppu->extraLeftRight;
  bool status_at_edges = ppu->statusBarAtEdges;
  memcpy(ppu, ppu_src, sizeof(*ppu));
  PpuSetViewport(ppu, origin, extra, status_at_edges);
  ppu->renderBuffer = renderBuffer;
  ppu->renderPitch = (uint32_t)pitch;
}

void ppu_reset(Ppu* ppu) {
  {
    size_t pitch = ppu->renderPitch;
    uint8_t *renderBuffer = ppu->renderBuffer;
    uint16_t origin = ppu->renderOrigin, extra = ppu->extraLeftRight;
    bool status_at_edges = ppu->statusBarAtEdges;
    memset(ppu, 0, sizeof(*ppu));
    PpuSetViewport(ppu, origin, extra, status_at_edges);
    PpuResetWideSpritePositions(ppu);
    ppu->renderBuffer = renderBuffer;
    ppu->renderPitch = (uint32_t)pitch;
  }
  ppu->vramIncrement = 1;
}

void ppu_saveload(Ppu *ppu, SaveLoadInfo *sli) {
  assert(offsetof(Ppu, cgwsel) + 1 - offsetof(Ppu, inidisp) == PPU_SAVESTATE_REGS_SIZE);
  assert(offsetof(Ppu, vram) + 0x10000 - offsetof(Ppu, cgram) == PPU_SAVESTATE_MEM_SIZE);
  uint32 version[2] = {'P' | 'P' << 8 | 'U' << 16 | '0' << 24, PPU_SAVESTATE_REGS_SIZE + PPU_SAVESTATE_MEM_SIZE};
  sli->func(sli, version, 8);
  sli->func(sli, &ppu->inidisp, PPU_SAVESTATE_REGS_SIZE);
  sli->func(sli, &ppu->cgram, PPU_SAVESTATE_MEM_SIZE);
}

void PpuBeginDrawing(Ppu *ppu, uint8_t *pixels, size_t pitch, uint32_t render_flags) {
  ppu->renderPitch = (uint)pitch;
  ppu->renderBuffer = pixels;
}

void PpuSetViewport(Ppu *ppu, int origin, int extra, bool status_bar_at_edges) {
  assert(extra >= 0 && origin >= extra && extra <= kPpuExtraLeftRight);
  ppu->renderOrigin = origin;
  ppu->extraLeftRight = extra;
  ppu->statusBarAtEdges = status_bar_at_edges;
}

void PpuResetWideSpritePositions(Ppu *ppu) {
  memset(ppu->spriteBank, 0, sizeof(ppu->spriteBank));
  for (int i = 0; i < countof(ppu->wideSpriteX); i++)
    ppu->wideSpriteX[i] = ppu->wideSpriteY[i] = INT16_MAX;
}

bool ppu_checkOverscan(Ppu* ppu) {
  // called at (0,225)
  ppu->frameOverscan = PPU_overscan(ppu); // set if we have a overscan-frame
  return ppu->frameOverscan;
}

void ppu_handleVblank(Ppu* ppu) {
  // called either right after ppu_checkOverscan at (0,225), or at (0,240)
  if(!PPU_forcedBlank(ppu)) {
    ppu->oamAdr = ppu->oamaddl;
    ppu->oamInHigh = ppu->oamaddh & 1;
    ppu->oamSecondWrite = false;
  }
  ppu->frameInterlace = PPU_interlace(ppu); // set if we have a interlaced frame
}

static inline void ClearBackdrop(PpuPixelPrioBufs *buf, int extra) {
  for (int i = kPpuExtraLeftRight - extra; i < kPpuExtraLeftRight + kPpuXPixels + extra; i++)
    buf->data[i] = 0x0500;
}

bool g_ppu_skip_draw;  // Zones: a zone nobody is looking at runs its PPU half (registers, HDMA, IRQ) without drawing pixels.

void ppu_runLine(Ppu* ppu, int line) {
  if(line == 0) {
    if (PPU_mosaicSize(ppu) != ppu->lastMosaicModulo) {
      int mod = PPU_mosaicSize(ppu);
      ppu->lastMosaicModulo = mod;
      for (int i = 0, j = 0; i < countof(ppu->mosaicModulo); i++) {
        ppu->mosaicModulo[i] = i - j;
        j = (j + 1 == mod ? 0 : j + 1);
      }
    }


    // pre-render line
    // TODO: this now happens halfway into the first line
    ppu->mosaicStartLine = 1;
    ppu->rangeOver = false;
    ppu->timeOver = false;
    ppu->evenFrame = !ppu->evenFrame;
  } else {  
    // Cache the brightness computation
    if (PPU_brightness(ppu) != ppu->lastBrightnessMult) {
      uint8_t ppu_brightness = PPU_brightness(ppu);
      ppu->lastBrightnessMult = ppu_brightness;
      for (int i = 0; i < 32; i++)
        ppu->brightnessMultHalf[i * 2] = ppu->brightnessMultHalf[i * 2 + 1] = ppu->brightnessMult[i] =
        ((i << 3) | (i >> 2)) * ppu_brightness / 15;
      // Store 31 extra entries to remove the need for clamping to 31.
      memset(&ppu->brightnessMult[32], ppu->brightnessMult[31], 31);
    }

    if (ppu->hudCapture && line - 1 < kPpuHudLines)
      memset(ppu->hudCapture + (line - 1) * kPpuXPixels, 0, kPpuXPixels * 4);
    // evaluate sprites
    ClearBackdrop(&ppu->objBuffer, ppu->extraLeftRight);
    ppu->lineHasSprites = false;
    if (!PPU_forcedBlank(ppu)) {
      ppu->lineHasSprites = ppu_evaluateSprites(ppu, line - 1, false, 0);
      if (ppu->extraLeftRight && (ppu->wideLeft[4] || ppu->wideRight[4] || ppu->wideCandleFlames)) {
        ppu->lineHasSprites |= ppu_evaluateSprites(ppu, line - 1, true, 0);
        if (ppu->wideCandleFlames) {
          ppu->lineHasSprites |= ppu_evaluateSprites(ppu, line - 1, true, -kPpuXPixels);
          ppu->lineHasSprites |= ppu_evaluateSprites(ppu, line - 1, true, kPpuXPixels);
        }
      }
    }

    if (g_ppu_skip_draw)
      return;
    if (g_new_ppu || ppu->extraLeftRight || ppu->fullWorldForeground) {
      PpuDrawWholeLine(ppu, line, ppu->renderBuffer + (line - 1) * ppu->renderPitch);
    } else {
      PpuDrawWholeLineOldPpu(ppu, line);
    }
  }
}

void ppu_drawWorldRow(Ppu *ppu, int row, uint8 *dest) {
  int y = (row + 1) & 255;
  int delta = row + 1 - y;
  uint16 v0 = ppu->vScroll[0], v1 = ppu->vScroll[1];
  bool sprites = ppu->lineHasSprites, range_over = ppu->rangeOver, time_over = ppu->timeOver;
  ppu->vScroll[0] += delta;
  ppu->vScroll[1] += delta;
  if ((v1 & 0x3ff) + row + 1 < 0)  // Above the picture: repeat its top tile row, not the wrapped-round bottom.
    ppu->vScroll[1] = ((row + 1) & 7) - y;
  ppu->lineHasSprites = false;
  ppu->extendedWorldRow = true;
  if (!PPU_forcedBlank(ppu)) {
    ClearBackdrop(&ppu->objBuffer, ppu->extraLeftRight);
    ppu->lineHasSprites = ppu_evaluateSprites(ppu, row, false, 0);
    if (ppu->wideLeft[4] || ppu->wideRight[4])
      ppu->lineHasSprites |= ppu_evaluateSprites(ppu, row, true, 0);
  }
  PpuDrawWholeLine(ppu, y, dest);
  ppu->extendedWorldRow = false;
  ppu->lineHasSprites = sprites;
  ppu->rangeOver = range_over;
  ppu->timeOver = time_over;
  ppu->vScroll[0] = v0;
  ppu->vScroll[1] = v1;
}

typedef struct PpuWindows {
  int16 edges[6];
  uint8 nr;
  uint8 bits;
} PpuWindows;

static void PpuWindows_Clear(PpuWindows *win, Ppu *ppu, uint layer) {
  int extra = ppu->extraLeftRight;
  int level_extra = PPU_mode(ppu) == 1 ? extra : 0;
  bool full_width = layer == 5 || (layer == 4 && ppu->wideCandleFlames);
  win->edges[0] = -(full_width ? extra : IntMin(level_extra, ppu->wideLeft[layer]));
  win->edges[1] = 256 + (full_width ? extra : IntMin(level_extra, ppu->wideRight[layer]));
  win->nr = 1;
  win->bits = 0;
}

static void PpuWindows_Calc(PpuWindows *win, Ppu *ppu, uint layer) {
  // Evaluate which spans to render based on the window settings.
  // There are at most 5 windows.
  // Algorithm from Snes9x
  uint32 winflags = GET_WINDOW_FLAGS(ppu, layer);
  uint nr = 1;
  PpuWindows_Clear(win, ppu, layer);
  int window_right = win->edges[1];
  uint i, j;
  int t;
  bool w1_ena = (winflags & kWindow1Enabled) && ppu->window1left <= ppu->window1right;
  if (w1_ena) {
    if (ppu->window1left > win->edges[0]) {
      win->edges[nr] = ppu->window1left;
      win->edges[++nr] = window_right;
    }
    if (ppu->window1right + 1 < window_right) {
      win->edges[nr] = ppu->window1right + 1;
      win->edges[++nr] = window_right;
    }
  }
  bool w2_ena = (winflags & kWindow2Enabled) && ppu->window2left <= ppu->window2right;
  if (w2_ena) {
    for (i = 0; i <= nr && (t = ppu->window2left) != win->edges[i]; i++) {
      if (t < win->edges[i]) {
        for (j = nr++; j >= i; j--)
          win->edges[j + 1] = win->edges[j];
        win->edges[i] = t;
        break;
      }
    }
    for (; i <= nr && (t = ppu->window2right + 1) != win->edges[i]; i++) {
      if (t < win->edges[i]) {
        for (j = nr++; j >= i; j--)
          win->edges[j + 1] = win->edges[j];
        win->edges[i] = t;
        break;
      }
    }
  }
  win->nr = nr;
  // get a bitmap of how regions map to windows
  uint8 w1_bits = 0, w2_bits = 0;
  if (w1_ena) {
    for (i = 0; win->edges[i] != ppu->window1left; i++);
    for (j = i; win->edges[j] != ppu->window1right + 1; j++);
    w1_bits = ((1 << (j - i)) - 1) << i;
  }
  if ((winflags & (kWindow1Enabled | kWindow1Inversed)) == (kWindow1Enabled | kWindow1Inversed))
    w1_bits = ~w1_bits;
  if (w2_ena) {
    for (i = 0; win->edges[i] != ppu->window2left; i++);
    for (j = i; win->edges[j] != ppu->window2right + 1; j++);
    w2_bits = ((1 << (j - i)) - 1) << i;
  }
  if ((winflags & (kWindow2Enabled | kWindow2Inversed)) == (kWindow2Enabled | kWindow2Inversed))
    w2_bits = ~w2_bits;
  win->bits = w1_bits | w2_bits;
}

// Draw a whole line of a 4bpp background layer into bgBuffers
static void PpuDrawBackground_4bpp(Ppu *ppu, uint y, bool sub, uint layer, PpuZbufType zhi, PpuZbufType zlo) {
#define DO_PIXEL(i) do { \
  pixel = (bits >> i) & 1 | (bits >> (7 + i)) & 2 | (bits >> (14 + i)) & 4 | (bits >> (21 + i)) & 8; \
  if ((bits & (0x01010101 << i)) && z > dstz[i]) dstz[i] = z + pixel; } while (0)
#define DO_PIXEL_HFLIP(i) do { \
  pixel = (bits >> (7 - i)) & 1 | (bits >> (14 - i)) & 2 | (bits >> (21 - i)) & 4 | (bits >> (28 - i)) & 8; \
  if ((bits & (0x80808080 >> i)) && z > dstz[i]) dstz[i] = z + pixel; } while (0)
#define READ_BITS(ta, tile) (addr = &ppu->vram[((ta) + (tile) * 16) & 0x7fff], addr[0] | addr[8] << 16)
  enum { kPaletteShift = 6 };
  if (!IS_SCREEN_ENABLED(ppu, sub, layer))
    return;  // layer is completely hidden
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, layer) ? PpuWindows_Calc(&win, ppu, layer) : PpuWindows_Clear(&win, ppu, layer);
  y += ppu->vScroll[layer];
  int sc_offs = PPU_bgTilemapAdr(ppu, layer) + (((y >> 3) & 0x1f) << 5);
  if ((y & 0x100) && PPU_bgTilemapHigher(ppu, layer))
    sc_offs += PPU_bgTilemapWider(ppu, layer) ? 0x800 : 0x400;
  const uint16 *tps[2] = {
    &ppu->vram[sc_offs & 0x7fff],
    &ppu->vram[sc_offs + (PPU_bgTilemapWider(ppu, layer) ? 0x400 : 0) & 0x7fff]
  };
  int tileadr = PPU_bgTileAdr(ppu, layer), pixel;
  int tileadr1 = tileadr + 7 - (y & 0x7), tileadr0 = tileadr + (y & 0x7);
  const uint16 *addr;
  for (size_t windex = 0; windex < win.nr; windex++) {
    if (win.bits & (1 << windex))
      continue;  // layer is disabled for this window part
    int left = win.edges[windex], right = win.edges[windex + 1];
    if (layer == 0 && ppu->wideForegroundTile) {
      left = IntMax(left, 0);
      right = IntMin(right, kPpuXPixels);
      if (left >= right)
        continue;
    }
    uint x = left + ppu->hScroll[layer];
    uint w = right - left;
    PpuZbufType *dstz = ppu->bgBuffers[sub].data + left + kPpuExtraLeftRight;
    const uint16 *tp = tps[x >> 8 & 1] + ((x >> 3) & 0x1f);
    const uint16 *tp_last = tps[x >> 8 & 1] + 31;
    const uint16 *tp_next = tps[(x >> 8 & 1) ^ 1];
#define NEXT_TP() if (tp != tp_last) tp += 1; else tp = tp_next, tp_next = tp_last - 31, tp_last = tp + 31;
    // Handle clipped pixels on left side
    if (x & 7) {
      int curw = IntMin(8 - (x & 7), w);
      w -= curw;
      uint32 tile = *tp;
      NEXT_TP();
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (bits) {
        z += ((tile & 0x1c00) >> kPaletteShift);
        if (tile & 0x4000) {
          bits >>= (x & 7), x += curw;
          do DO_PIXEL(0); while (bits >>= 1, dstz++, --curw);
        } else {
          bits <<= (x & 7), x += curw;
          do DO_PIXEL_HFLIP(0); while (bits <<= 1, dstz++, --curw);
        }
      } else {
        dstz += curw;
      }
    }
    // Handle full tiles in the middle
    while (w >= 8) {
      uint32 tile = *tp;
      NEXT_TP();
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (bits) {
        z += ((tile & 0x1c00) >> kPaletteShift);
        if (tile & 0x4000) {
          DO_PIXEL(0); DO_PIXEL(1); DO_PIXEL(2); DO_PIXEL(3);
          DO_PIXEL(4); DO_PIXEL(5); DO_PIXEL(6); DO_PIXEL(7);
        } else {
          DO_PIXEL_HFLIP(0); DO_PIXEL_HFLIP(1); DO_PIXEL_HFLIP(2); DO_PIXEL_HFLIP(3);
          DO_PIXEL_HFLIP(4); DO_PIXEL_HFLIP(5); DO_PIXEL_HFLIP(6); DO_PIXEL_HFLIP(7);
        }
      }
      dstz += 8, w -= 8;
    }
    // Handle remaining clipped part
    if (w) {
      uint32 tile = *tp;
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (bits) {
        z += ((tile & 0x1c00) >> kPaletteShift);
        if (tile & 0x4000) {
          do DO_PIXEL(0); while (bits >>= 1, dstz++, --w);
        } else {
          do DO_PIXEL_HFLIP(0); while (bits <<= 1, dstz++, --w);
        }
      }
    }
  }
#undef READ_BITS
#undef DO_PIXEL
#undef DO_PIXEL_HFLIP
}

// Draw a whole line of a 2bpp background layer into bgBuffers
static void PpuDrawBackground_2bpp(Ppu *ppu, uint y, bool sub, uint layer,
                                   PpuZbufType zhi, PpuZbufType zlo, PpuZbufType *output) {
#define DO_PIXEL(i) do { \
  pixel = (bits >> i) & 1 | (bits >> (7 + i)) & 2; \
  if (pixel && z > dstz[i]) dstz[i] = z + pixel; } while (0)
#define DO_PIXEL_HFLIP(i) do { \
  pixel = (bits >> (7 - i)) & 1 | (bits >> (14 - i)) & 2; \
  if (pixel && z > dstz[i]) dstz[i] = z + pixel; } while (0)
#define READ_BITS(ta, tile) (addr = &ppu->vram[(ta) + (tile) * 8 & 0x7fff], addr[0])
  enum { kPaletteShift = 8 };
  if (!IS_SCREEN_ENABLED(ppu, sub, layer))
    return;  // layer is completely hidden
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, layer) ? PpuWindows_Calc(&win, ppu, layer) : PpuWindows_Clear(&win, ppu, layer);
  y += ppu->vScroll[layer];
  int sc_offs = PPU_bgTilemapAdr(ppu, layer) + (((y >> 3) & 0x1f) << 5);
  if ((y & 0x100) && PPU_bgTilemapHigher(ppu, layer))
    sc_offs += PPU_bgTilemapWider(ppu, layer) ? 0x800 : 0x400;
  const uint16 *tps[2] = {
    &ppu->vram[sc_offs & 0x7fff],
    &ppu->vram[sc_offs + (PPU_bgTilemapWider(ppu, layer) ? 0x400 : 0) & 0x7fff]
  };
  int tileadr = PPU_bgTileAdr(ppu, layer), pixel;
  int tileadr1 = tileadr + 7 - (y & 0x7), tileadr0 = tileadr + (y & 0x7);

  const uint16 *addr;
  for (size_t windex = 0; windex < win.nr; windex++) {
    if (win.bits & (1 << windex))
      continue;  // layer is disabled for this window part
    uint x = win.edges[windex] + ppu->hScroll[layer];
    uint w = win.edges[windex + 1] - win.edges[windex];
    PpuZbufType *dstz = output + win.edges[windex] + kPpuExtraLeftRight;
    const uint16 *tp = tps[x >> 8 & 1] + ((x >> 3) & 0x1f);
    const uint16 *tp_last = tps[x >> 8 & 1] + 31;
    const uint16 *tp_next = tps[(x >> 8 & 1) ^ 1];

#define NEXT_TP() if (tp != tp_last) tp += 1; else tp = tp_next, tp_next = tp_last - 31, tp_last = tp + 31;
    // Handle clipped pixels on left side
    if (x & 7) {
      int curw = IntMin(8 - (x & 7), w);
      w -= curw;
      uint32 tile = *tp;
      NEXT_TP();
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (bits) {
        z += ((tile & 0x1c00) >> kPaletteShift);
        if (tile & 0x4000) {
          bits >>= (x & 7), x += curw;
          do DO_PIXEL(0); while (bits >>= 1, dstz++, --curw);
        } else {
          bits <<= (x & 7), x += curw;
          do DO_PIXEL_HFLIP(0); while (bits <<= 1, dstz++, --curw);
        }
      } else {
        dstz += curw;
      }
    }
    // Handle full tiles in the middle
    while (w >= 8) {
      uint32 tile = *tp;
      NEXT_TP();
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (bits) {
        z += ((tile & 0x1c00) >> kPaletteShift);
        if (tile & 0x4000) {
          DO_PIXEL(0); DO_PIXEL(1); DO_PIXEL(2); DO_PIXEL(3);
          DO_PIXEL(4); DO_PIXEL(5); DO_PIXEL(6); DO_PIXEL(7);
        } else {
          DO_PIXEL_HFLIP(0); DO_PIXEL_HFLIP(1); DO_PIXEL_HFLIP(2); DO_PIXEL_HFLIP(3);
          DO_PIXEL_HFLIP(4); DO_PIXEL_HFLIP(5); DO_PIXEL_HFLIP(6); DO_PIXEL_HFLIP(7);
        }
      }
      dstz += 8, w -= 8;
    }
    // Handle remaining clipped part
    if (w) {
      uint32 tile = *tp;
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (bits) {
        z += ((tile & 0x1c00) >> kPaletteShift);
        if (tile & 0x4000) {
          do DO_PIXEL(0); while (bits >>= 1, dstz++, --w);
        } else {
          do DO_PIXEL_HFLIP(0); while (bits <<= 1, dstz++, --w);
        }
      }
    }
  }
#undef NEXT_TP
#undef READ_BITS
#undef DO_PIXEL
#undef DO_PIXEL_HFLIP
}


// Draw a whole line of a 4bpp background layer into bgBuffers, with mosaic applied
static int PpuMosaicStart(const Ppu *ppu, int x) {
  if ((unsigned)x < kPpuXPixels)
    return ppu->mosaicModulo[x];
  int size = PPU_mosaicSize(ppu);
  int remainder = x % size;
  return x - remainder - (remainder < 0 ? size : 0);
}

static void PpuDrawBackground_4bpp_mosaic(Ppu *ppu, uint y, bool sub, uint layer, PpuZbufType zhi, PpuZbufType zlo) {
#define GET_PIXEL() pixel = (bits) & 1 | (bits >> 7) & 2 | (bits >> 14) & 4 | (bits >> 21) & 8
#define GET_PIXEL_HFLIP() pixel = (bits >> 7) & 1 | (bits >> 14) & 2 | (bits >> 21) & 4 | (bits >> 28) & 8
#define READ_BITS(ta, tile) (addr = &ppu->vram[((ta) + (tile) * 16) & 0x7fff], addr[0] | addr[8] << 16)
  enum { kPaletteShift = 6 };
  if (!IS_SCREEN_ENABLED(ppu, sub, layer))
    return;  // layer is completely hidden
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, layer) ? PpuWindows_Calc(&win, ppu, layer) : PpuWindows_Clear(&win, ppu, layer);
  y = ppu->mosaicModulo[y] + ppu->vScroll[layer];
  int sc_offs = PPU_bgTilemapAdr(ppu, layer) + (((y >> 3) & 0x1f) << 5);
  if ((y & 0x100) && PPU_bgTilemapHigher(ppu, layer))
    sc_offs += PPU_bgTilemapWider(ppu, layer) ? 0x800 : 0x400;
  const uint16 *tps[2] = {
    &ppu->vram[sc_offs & 0x7fff],
    &ppu->vram[sc_offs + (PPU_bgTilemapWider(ppu, layer) ? 0x400 : 0) & 0x7fff]
  };
  int tileadr = PPU_bgTileAdr(ppu, layer), pixel;
  int tileadr1 = tileadr + 7 - (y & 0x7), tileadr0 = tileadr + (y & 0x7);
  const uint16 *addr;
  for (size_t windex = 0; windex < win.nr; windex++) {
    if (win.bits & (1 << windex))
      continue;  // layer is disabled for this window part
    int sx = win.edges[windex], right = win.edges[windex + 1];
    if (layer == 0 && ppu->wideForegroundTile) {
      sx = IntMax(sx, 0);
      right = IntMin(right, kPpuXPixels);
      if (sx >= right)
        continue;
    }
    PpuZbufType *dstz = ppu->bgBuffers[sub].data + sx + kPpuExtraLeftRight;
    int mosaic_size = PPU_mosaicSize(ppu);
    while (sx < right) {
      int anchor = PpuMosaicStart(ppu, sx);
      uint x = anchor + ppu->hScroll[layer];
      int w = IntMin(mosaic_size - (sx - anchor), right - sx);
      uint32 tile = tps[x >> 8 & 1][(x >> 3) & 0x1f];
      x &= 7;
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (tile & 0x4000) bits >>= x, GET_PIXEL(); else bits <<= x, GET_PIXEL_HFLIP();
      if (pixel) {
        pixel += (tile & 0x1c00) >> kPaletteShift;
        int i = 0;
        do {
          if (z > dstz[i])
            dstz[i] = pixel + z;
        } while (++i != w);
      }
      dstz += w;
      sx += w;
    }
  }
#undef READ_BITS
#undef GET_PIXEL
#undef GET_PIXEL_HFLIP
}

// Draw a whole line of a 2bpp background layer into bgBuffers, with mosaic applied
static void PpuDrawBackground_2bpp_mosaic(Ppu *ppu, int y, bool sub, uint layer, PpuZbufType zhi, PpuZbufType zlo) {
#define GET_PIXEL() pixel = (bits) & 1 | (bits >> 7) & 2
#define GET_PIXEL_HFLIP() pixel = (bits >> 7) & 1 | (bits >> 14) & 2
#define READ_BITS(ta, tile) (addr = &ppu->vram[((ta) + (tile) * 8) & 0x7fff], addr[0])
  enum { kPaletteShift = 8 };
  if (!IS_SCREEN_ENABLED(ppu, sub, layer))
    return;  // layer is completely hidden
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, layer) ? PpuWindows_Calc(&win, ppu, layer) : PpuWindows_Clear(&win, ppu, layer);
  y = ppu->mosaicModulo[y] + ppu->vScroll[layer];
  int sc_offs = PPU_bgTilemapAdr(ppu, layer) + (((y >> 3) & 0x1f) << 5);
  if ((y & 0x100) && PPU_bgTilemapHigher(ppu, layer))
    sc_offs += PPU_bgTilemapWider(ppu, layer) ? 0x800 : 0x400;
  const uint16 *tps[2] = {
    &ppu->vram[sc_offs & 0x7fff],
    &ppu->vram[sc_offs + (PPU_bgTilemapWider(ppu, layer) ? 0x400 : 0) & 0x7fff]
  };
  int tileadr = PPU_bgTileAdr(ppu, layer), pixel;
  int tileadr1 = tileadr + 7 - (y & 0x7), tileadr0 = tileadr + (y & 0x7);
  const uint16 *addr;
  for (size_t windex = 0; windex < win.nr; windex++) {
    if (win.bits & (1 << windex))
      continue;  // layer is disabled for this window part
    int sx = win.edges[windex], right = win.edges[windex + 1];
    PpuZbufType *dstz = ppu->bgBuffers[sub].data + sx + kPpuExtraLeftRight;
    int mosaic_size = PPU_mosaicSize(ppu);
    while (sx < right) {
      int anchor = PpuMosaicStart(ppu, sx);
      uint x = anchor + ppu->hScroll[layer];
      int w = IntMin(mosaic_size - (sx - anchor), right - sx);
      uint32 tile = tps[x >> 8 & 1][(x >> 3) & 0x1f];
      x &= 7;
      int ta = (tile & 0x8000) ? tileadr1 : tileadr0;
      PpuZbufType z = (tile & 0x2000) ? zhi : zlo;
      uint32 bits = READ_BITS(ta, tile & 0x3ff);
      if (tile & 0x4000) bits >>= x, GET_PIXEL(); else bits <<= x, GET_PIXEL_HFLIP();
      if (pixel) {
        pixel += (tile & 0x1c00) >> kPaletteShift;
        uint i = 0;
        do {
          if (z > dstz[i])
            dstz[i] = pixel + z;
        } while (++i != w);
      }
      dstz += w;
      sx += w;
    }
  }
#undef READ_BITS
#undef GET_PIXEL
#undef GET_PIXEL_HFLIP
}


// Assumes it's drawn on an empty backdrop
static void PpuDrawBackground_mode7(Ppu *ppu, uint y, bool sub, PpuZbufType z) {
  int layer = 0;
  if (!IS_SCREEN_ENABLED(ppu, sub, layer))
    return;  // layer is completely hidden
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, layer) ? PpuWindows_Calc(&win, ppu, layer) : PpuWindows_Clear(&win, ppu, layer);

  // expand 13-bit values to signed values
  int hScroll = ((int16_t)(ppu->m7matrix[6] << 3)) >> 3;
  int vScroll = ((int16_t)(ppu->m7matrix[7] << 3)) >> 3;
  int xCenter = ((int16_t)(ppu->m7matrix[4] << 3)) >> 3;
  int yCenter = ((int16_t)(ppu->m7matrix[5] << 3)) >> 3;
  int clippedH = hScroll - xCenter;
  int clippedV = vScroll - yCenter;
  clippedH = (clippedH & 0x2000) ? (clippedH | ~1023) : (clippedH & 1023);
  clippedV = (clippedV & 0x2000) ? (clippedV | ~1023) : (clippedV & 1023);
  uint8 mosaic_enabled = PPU_mosaicEnabled(ppu, 0);
  if (mosaic_enabled)
    y = ppu->mosaicModulo[y];
  uint32 ry = PPU_m7yFlip(ppu) ? 255 - y : y;
  uint32 m7startX = (ppu->m7matrix[0] * clippedH & ~63) + (ppu->m7matrix[1] * ry & ~63) +
    (ppu->m7matrix[1] * clippedV & ~63) + (xCenter << 8);
  uint32 m7startY = (ppu->m7matrix[2] * clippedH & ~63) + (ppu->m7matrix[3] * ry & ~63) +
    (ppu->m7matrix[3] * clippedV & ~63) + (yCenter << 8);
  for (size_t windex = 0; windex < win.nr; windex++) {
    if (win.bits & (1 << windex))
      continue;  // layer is disabled for this window part
    int x = win.edges[windex], x2 = win.edges[windex + 1], tile;
    PpuZbufType *dstz = ppu->bgBuffers[sub].data + x + kPpuExtraLeftRight;
    PpuZbufType *dstz_end = ppu->bgBuffers[sub].data + x2 + kPpuExtraLeftRight;
    uint32 rx = PPU_m7xFlip(ppu) ? 255 - x : x;
    uint32 xpos = m7startX + ppu->m7matrix[0] * rx;
    uint32 ypos = m7startY + ppu->m7matrix[2] * rx;
    uint32 dx = PPU_m7xFlip(ppu) ? -ppu->m7matrix[0] : ppu->m7matrix[0];
    uint32 dy = PPU_m7xFlip(ppu) ? -ppu->m7matrix[2] : ppu->m7matrix[2];
    uint32 outside_value = PPU_m7largeField(ppu) ? 0x3ffff : 0xffffffff;
    bool char_fill = PPU_m7charFill(ppu);
    if (mosaic_enabled) {
      int w = PPU_mosaicSize(ppu) - (x - PpuMosaicStart(ppu, x));
      do {
        w = IntMin(w, dstz_end - dstz);
        if ((uint32)(xpos | ypos) > outside_value) {
          if (!char_fill)
            continue;
          tile = 0;
        } else {
          tile = ppu->vram[(ypos >> 11 & 0x7f) * 128 + (xpos >> 11 & 0x7f)] & 0xff;
        }
        uint8 pixel = ppu->vram[tile * 64 + (ypos >> 8 & 7) * 8 + (xpos >> 8 & 7)] >> 8;
        if (pixel) {
          int i = 0;
          do dstz[i] = pixel + z; while (++i != w);
        }
      } while (xpos += dx * w, ypos += dy * w, dstz += w, w = PPU_mosaicSize(ppu), dstz_end - dstz != 0);
    } else {
      do {
        if ((uint32)(xpos | ypos) > outside_value) {
          if (!char_fill)
            continue;
          tile = 0;
        } else {
          tile = ppu->vram[(ypos >> 11 & 0x7f) * 128 + (xpos >> 11 & 0x7f)] & 0xff;
        }
        uint8 pixel = ppu->vram[tile * 64 + (ypos >> 8 & 7) * 8 + (xpos >> 8 & 7)] >> 8;
        if (pixel)
          dstz[0] = pixel + z;
      } while (xpos += dx, ypos += dy, ++dstz != dstz_end);
    }
  }
}

static void PpuDrawSprites(Ppu *ppu, uint y, uint sub, bool clear_backdrop) {
  int layer = 4;
  if (!IS_SCREEN_ENABLED(ppu, sub, layer))
    return;  // layer is completely hidden
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, layer) ? PpuWindows_Calc(&win, ppu, layer) : PpuWindows_Clear(&win, ppu, layer);
  for (size_t windex = 0; windex < win.nr; windex++) {
    if (win.bits & (1 << windex))
      continue;  // layer is disabled for this window part
    int left = win.edges[windex];
    int width = win.edges[windex + 1] - left;
    PpuZbufType *src = ppu->objBuffer.data + left + kPpuExtraLeftRight;
    PpuZbufType *dst = ppu->bgBuffers[sub].data + left + kPpuExtraLeftRight;
    if (clear_backdrop) {
      memcpy(dst, src, width * sizeof(uint16));
    } else {
      do {
        if (src[0] > dst[0])
          dst[0] = src[0];
      } while (src++, dst++, --width);
    }
  }
}

static void PpuDrawWideForegroundSpan(Ppu *ppu, bool sub, int y, int left, int right, bool mosaic) {
  PpuZbufType *dst = ppu->bgBuffers[sub].data + kPpuExtraLeftRight;
  int scroll = ppu->hScroll[0];
  int base = PPU_bgTileAdr(ppu, 0);
  for (int sx = left; sx < right;) {
    int anchor = mosaic ? PpuMosaicStart(ppu, sx) : sx;
    int x = anchor + scroll;
    int width = mosaic ? PPU_mosaicSize(ppu) - (sx - anchor) : 8 - (x & 7);
    int end = IntMin(sx + width, right);
    uint16 tile;
    uint16_t ext[8];
    bool in_front;
    if (ppu->extTerrainRun && ppu->extTerrainRun(anchor, scroll, y, mosaic ? 1 : end - sx, ext, &in_front)) {
      PpuZbufType marker = in_front ? 0xc0ff : 0x80ff;
      for (int pos = sx; pos < end; pos++) {
        uint16_t c = ext[mosaic ? 0 : pos - sx];  // A mosaic block takes its anchor pixel's colour.
        if (c && marker > dst[pos]) {
          dst[pos] = marker;  // Marker: no native CGRAM entry has low 12 bits 0x0ff on layer 1.
          ppu->extColor[sub][pos + kPpuExtraLeftRight] = c & 0x7fff;
        }
      }
    } else if (ppu->wideForegroundTile(anchor, scroll, y, &tile)) {
      int row = y & 7;
      if (tile & 0x8000)
        row = 7 - row;
      const uint16 *planes = &ppu->vram[(base + (tile & 0x3ff) * 16 + row) & 0x7fff];
      uint32 planes_bits = planes[0] | (uint32)planes[8] << 16;
      PpuZbufType priority = (tile & 0x2000 ? 0xc000 : 0x8000) + ((tile & 0x1c00) >> 6);
      for (int pos = sx; pos < end; pos++) {
        int col = (x + (mosaic ? 0 : pos - sx)) & 7;
        uint32 bits = planes_bits >> (tile & 0x4000 ? col : 7 - col);
        unsigned pixel = (bits & 1) | ((bits >> 7) & 2) | ((bits >> 14) & 4) | ((bits >> 21) & 8);
        if (pixel && priority > dst[pos])
          dst[pos] = priority + pixel;
      }
    }
    sx = end;
  }
}

static void PpuDrawWideForeground(Ppu *ppu, int y, bool sub, bool mosaic) {
  PpuWindows win;
  IS_SCREEN_WINDOWED(ppu, sub, 0) ? PpuWindows_Calc(&win, ppu, 0) : PpuWindows_Clear(&win, ppu, 0);
  y = (mosaic ? ppu->mosaicModulo[y] : y) + ppu->vScroll[0];
  for (int i = 0; i < win.nr; i++) {
    if (win.bits & (1 << i))
      continue;
    if (ppu->extendedWorldRow || ppu->fullWorldForeground) {
      PpuDrawWideForegroundSpan(ppu, sub, y, win.edges[i], win.edges[i + 1], mosaic);
    } else {
      PpuDrawWideForegroundSpan(ppu, sub, y, win.edges[i], IntMin(win.edges[i + 1], 0), mosaic);
      PpuDrawWideForegroundSpan(ppu, sub, y, IntMax(win.edges[i], kPpuXPixels), win.edges[i + 1], mosaic);
    }
  }
}

static void PpuDrawBackgrounds(Ppu *ppu, int y, bool sub) {
  // Top 4 bits contain the prio level, and bottom 4 bits the layer type.
  // SPRITE_PRIO_TO_PRIO can be used to convert from obj prio to this prio.
  //  15: BG3 tiles with priority 1 if bit 3 of $2105 is set
  //  14: Sprites with priority 3 (4 * sprite_prio + 2)
  //  12: BG1 tiles with priority 1
  //  11: BG2 tiles with priority 1
  //  10: Sprites with priority 2 (4 * sprite_prio + 2)
  //  8: BG1 tiles with priority 0
  //  7: BG2 tiles with priority 0
  //  6: Sprites with priority 1 (4 * sprite_prio + 2)
  //  3: BG3 tiles with priority 1 if bit 3 of $2105 is clear
  //  2: Sprites with priority 0 (4 * sprite_prio + 2)
  //  1: BG3 tiles with priority 0
  //  0: backdrop

  if (PPU_mode(ppu) == 1) {
    if (ppu->lineHasSprites)
      PpuDrawSprites(ppu, y, sub, true);

    bool mosaic_size = !ppu->extendedWorldRow && PPU_mosaicSize(ppu) > 1;
    bool foreground_mosaic = mosaic_size && PPU_mosaicEnabled(ppu, 0);
    if (!ppu->extendedWorldRow && !ppu->fullWorldForeground) {
      if (foreground_mosaic)
        PpuDrawBackground_4bpp_mosaic(ppu, y, sub, 0, 0xc000, 0x8000);
      else
        PpuDrawBackground_4bpp(ppu, y, sub, 0, 0xc000, 0x8000);
    }
    if (ppu->wideForegroundTile && IS_SCREEN_ENABLED(ppu, sub, 0))
      PpuDrawWideForeground(ppu, y, sub, foreground_mosaic);

    if (mosaic_size && PPU_mosaicEnabled(ppu, 1))
      PpuDrawBackground_4bpp_mosaic(ppu, y, sub, 1, 0xb100, 0x7100);
    else
      PpuDrawBackground_4bpp(ppu, y, sub, 1, 0xb100, 0x7100);

    if (ppu->extendedWorldRow)
      return;
    uint bg3prio = PPU_bg3priority(ppu) ? 0xf200 : 0x3200;
    if (ppu->hudCapture && PPU_bgTilemapAdr(ppu, 2) == 0x5000 && ppu->drawStatusBar && y <= 37) {
      // The status bar goes to its own overlay so it stays put while the world zooms.
      if (sub)
        return;
      PpuPixelPrioBufs layer = {0};
      PpuDrawBackground_2bpp(ppu, y, sub, 2, bg3prio, 0x1200, layer.data);
      const PpuZbufType *tiles = layer.data + kPpuExtraLeftRight;
      uint32_t *hud = ppu->hudCapture + (y - 1) * kPpuXPixels;
      for (int x = 0; x < kPpuXPixels; x++)
        if ((tiles[x] & 0xff) && !hud[x])
          hud[x] = PpuHudColor(ppu, tiles[x] & 0xff);
    } else if (mosaic_size && PPU_mosaicEnabled(ppu, 2))
      PpuDrawBackground_2bpp_mosaic(ppu, y, sub, 2, bg3prio, 0x1200);
    else if (ppu->extraLeftRight && PPU_bgTilemapAdr(ppu, 2) == 0x5000 &&
             ppu->statusBarAtEdges && ppu->drawStatusBar && y <= 37) {
      PpuPixelPrioBufs layer = {0};
      PpuDrawBackground_2bpp(ppu, y, sub, 2, bg3prio, 0x1200, layer.data);
      const PpuZbufType *tiles = layer.data + kPpuExtraLeftRight;
      PpuZbufType *screen = ppu->bgBuffers[sub].data + kPpuExtraLeftRight;
      int extra = ppu->extraLeftRight;
      for (int x = 0; x < kPpuXPixels; x++) {
        int offset = x < 112 ? -extra : x >= 144 ? extra : 0;
        if (tiles[x] > screen[x + offset])
          screen[x + offset] = tiles[x];
      }
    } else {
      PpuDrawBackground_2bpp(ppu, y, sub, 2, bg3prio, 0x1200, ppu->bgBuffers[sub].data);
    }
  } else {
    // mode 7
    PpuDrawBackground_mode7(ppu, y, sub, 0x5000);
    if (ppu->lineHasSprites)
      PpuDrawSprites(ppu, y, sub, false);
  }
}

static void PpuDrawOverworldBackdrop(const Ppu *ppu, uint32 *dst, int left, int right, unsigned y) {
  // The submitted 10x10 icons are white on RGB(222, 206, 173).
  static const uint16 icons[][10] = {
    {0x000, 0x030, 0x0fc, 0x0fc, 0x1fe, 0x1fe, 0x1fe, 0x078, 0x078, 0x000},  // Mushroom
    {0x000, 0x030, 0x030, 0x1fe, 0x0fc, 0x078, 0x0fc, 0x0cc, 0x102, 0x000},  // Star
    {0x000, 0x0fc, 0x186, 0x1fe, 0x0fc, 0x030, 0x1b6, 0x0fc, 0x078, 0x000},  // Flower
  };
  const uint8 *brightness = ppu->brightnessMult;
  uint32 paper = brightness[27] << 16 | brightness[25] << 8 | brightness[21];
  uint32 white = brightness[31] * 0x010101u;
  const PpuZbufType *pixels = ppu->bgBuffers[0].data + kPpuExtraLeftRight;

  // Layer 3 contains both the native wallpaper and the map frame, shadow and labels.
  // Read its tile IDs to distinguish the wallpaper glyphs from white text.
  unsigned tile_y = (y + ppu->vScroll[2]) & 511;
  unsigned map_row = 0x5000 + ((tile_y >> 3) & 31) * 32 + ((tile_y & 256) ? 0x800 : 0);
  unsigned grid_row = (y + 3) / 24;
  unsigned icon_y = (y + 3) % 24;
  int row_offset = 165 - (grid_row & 1) * 14;

  for (int x = left; x < right; x++, dst++) {
    unsigned grid_x = x + row_offset;
    unsigned icon_x = grid_x % 28;
    unsigned icon = (grid_x / 28 + (grid_row & 1) * 2) % countof(icons);
    bool ink = icon_x < 10 && icon_y < 10 && (icons[icon][icon_y] & (1 << icon_x));

    if (x < 0 || x >= kPpuXPixels) {
      *dst = ink ? white : paper;
      continue;
    }

    unsigned tile_x = (x + ppu->hScroll[2]) & 511;
    uint16 tile = ppu->vram[map_row + ((tile_x >> 3) & 31) + ((tile_x & 256) ? 0x400 : 0)] & 0x3fff;
    PpuZbufType pixel = pixels[x];
    unsigned palette_index = pixel & 0xff;
    bool bg3 = ((pixel >> 8) & 15) == 2;
    bool old_icon = tile >= 0x3895 && tile <= 0x3897;
    bool empty_header = tile == 0x2cfc && pixel == 0x0500;
    if (empty_header || (bg3 && (palette_index == 0x19 || old_icon))) {
      *dst = ink ? white : paper;
    } else if (bg3 && ink && tile >= 0x2cd4 && tile <= 0x2cd6 && palette_index >= 13 && palette_index <= 15) {
      // Keep the map's original offset and stepped shadow, including over the new icons.
      uint16 shade = ppu->cgram[palette_index];
      *dst = brightness[(shade & 31) * 31 / 27] << 16 |
             brightness[((shade >> 5) & 31) * 31 / 25] << 8 |
             brightness[((shade >> 10) & 31) * 31 / 21];
    }
  }
}

static inline uint16 PpuColor(Ppu *ppu, int sub, int i) {
  unsigned color = ppu->bgBuffers[sub].data[i] & 0xfff;
  if (ppu->extTerrainRun && color == 0x0ff)
    return ppu->extColor[sub][i];
  // OBJ layer 4, transparent index 0 of row 8 cannot be a visible pixel.
  if (color == 0x480)
    return ppu->spriteColor[i];
  return ppu->cgram[color & 0xff];
}

static NOINLINE void PpuDrawWholeLine(Ppu *ppu, uint y, uint8 *dest) {
  uint32 *dst = (uint32 *)dest + ppu->renderOrigin - ppu->extraLeftRight;
  if (PPU_forcedBlank(ppu)) {
    size_t n = sizeof(uint32) * (256 + ppu->extraLeftRight * 2);
    memset(dst, 0, n);
    return;
  }

  // Default background is backdrop
  ClearBackdrop(&ppu->bgBuffers[0], ppu->extraLeftRight);

  // Render main screen
  PpuDrawBackgrounds(ppu, y, false);

  // Render also the subscreen?
  bool rendered_subscreen = false;
  if (PPU_preventMathMode(ppu) != 3 && PPU_addSubscreen(ppu) && PPU_mathEnabled(ppu)) {
    ClearBackdrop(&ppu->bgBuffers[1], ppu->extraLeftRight);
    if (ppu->screenEnabled[1] != 0) {
      PpuDrawBackgrounds(ppu, y, true);
      rendered_subscreen = true;
    }
  }

  uint32 sky[kPpuBufferWidth];
  if (ppu->extSky)
    ppu->extSky(-ppu->extraLeftRight, kPpuXPixels + ppu->extraLeftRight, y + ppu->vScroll[0], sky);

  // Color window affects the drawing mode in each region
  PpuWindows cwin;
  PpuWindows_Calc(&cwin, ppu, 5);
  static const uint8 kCwBitsMod[8] = {
    0x00, 0xff, 0xff, 0x00,
    0xff, 0x00, 0xff, 0x00,
  };
  uint32 cw_clip_math = ((cwin.bits & kCwBitsMod[PPU_clipMode(ppu)]) ^ kCwBitsMod[PPU_clipMode(ppu) + 4]) |
    ((cwin.bits & kCwBitsMod[PPU_preventMathMode(ppu)]) ^ kCwBitsMod[PPU_preventMathMode(ppu) + 4]) << 8;

  uint32 windex = 0;
  do {
    int span_left = cwin.edges[windex], span_right = cwin.edges[windex + 1];
    uint32 left = span_left + kPpuExtraLeftRight, right = span_right + kPpuExtraLeftRight;
    uint32 *span_start = dst;
    // If clip is set, then zero out the rgb values from the main screen.
    uint32 clip_color_mask = (cw_clip_math & 1) ? 0x1f : 0;
    uint32 math_enabled_cur = PPU_mathEnabled(ppu) & ((cw_clip_math & 0x100) ? -1 : 0);
    uint32 fixed_color = ppu->fixedColor;
    if (math_enabled_cur == 0 || fixed_color == 0 && !PPU_halfColor(ppu) && !rendered_subscreen) {
      // Math is disabled (or has no effect), so can avoid the per-pixel maths check
      uint32 i = left;
      do {
        uint32 color = PpuColor(ppu, 0, i);
        dst[0] = ppu->brightnessMult[color & clip_color_mask] << 16 |
          ppu->brightnessMult[(color >> 5) & clip_color_mask] << 8 |
          ppu->brightnessMult[(color >> 10) & clip_color_mask];
      } while (dst++, ++i < right);
    } else {
      uint8 *half_color_map = PPU_halfColor(ppu) ? ppu->brightnessMultHalf : ppu->brightnessMult;
      // Store this in locals
      math_enabled_cur |= PPU_addSubscreen(ppu) << 8 | PPU_subtractColor(ppu) << 9;
      // Need to check for each pixel whether to use math or not based on the main screen layer.
      uint32 i = left;
      do {
        uint32 color = PpuColor(ppu, 0, i), color2;
        uint8 main_layer = (ppu->bgBuffers[0].data[i] >> 8) & 0xf;
        uint32 r = color & clip_color_mask;
        uint32 g = (color >> 5) & clip_color_mask;
        uint32 b = (color >> 10) & clip_color_mask;
        uint8 *color_map = ppu->brightnessMult;
        if (math_enabled_cur & (1 << main_layer)) {
          if (math_enabled_cur & 0x100) {  // addSubscreen ?
            if ((ppu->bgBuffers[1].data[i] & 0xff) != 0)
              color2 = PpuColor(ppu, 1, i), color_map = half_color_map;
            else  // Don't halve if PPU_addSubscreen(ppu) && backdrop
              color2 = fixed_color;
          } else {
            color2 = fixed_color, color_map = half_color_map;
          }
          uint32 r2 = (color2 & 0x1f), g2 = ((color2 >> 5) & 0x1f), b2 = ((color2 >> 10) & 0x1f);
          if (math_enabled_cur & 0x200) {  // subtractColor?
            r = (r >= r2) ? r - r2 : 0;
            g = (g >= g2) ? g - g2 : 0;
            b = (b >= b2) ? b - b2 : 0;
          } else {
            r += r2;
            g += g2;
            b += b2;
          }
        }
        dst[0] = color_map[b] | color_map[g] << 8 | color_map[r] << 16;
      } while (dst++, ++i < right);
    }
    // Only through transparent main-screen pixels. Keep fixed-color effects
    // (lava, lightning) and the detail of a BG2 wall added on the subscreen.
    if (clip_color_mask && ppu->extBackdrop) {
      for (int x = span_left; x < span_right; x++) {
        int i = x + kPpuExtraLeftRight;
        if (ppu->bgBuffers[0].data[i] != 0x0500) continue;
        uint32 original = span_start[x - span_left];
        bool wall = rendered_subscreen && (ppu->bgBuffers[1].data[i] >> 8 & 15) == 1;
        if (original && !wall) continue;
        uint16 c = ppu->extBackdrop(x, y - 1);
        uint32 rgb = ppu->brightnessMult[c & 31] << 16 |
            ppu->brightnessMult[c >> 5 & 31] << 8 | ppu->brightnessMult[c >> 10 & 31];
        span_start[x - span_left] = wall ? rgb - ((rgb >> 2) & 0x3f3f3f) + ((original >> 2) & 0x3f3f3f) : rgb;
      }
    }
    if (clip_color_mask && ppu->extSky) {
      int w = ppu->skyWeight, sw = w * ppu->brightnessMult[31] / 255;
      for (int x = span_left; x < span_right; x++) {
        int layer = ppu->bgBuffers[0].data[x + kPpuExtraLeftRight] >> 8 & 15;
        if (layer != 1 && layer != 5) continue;
        uint32 a = span_start[x - span_left], b = sky[x + ppu->extraLeftRight];
        span_start[x - span_left] = (uint32)w << 24 |
          (((a & 0xff00ff) * (256 - w) + (b & 0xff00ff) * sw) >> 8 & 0xff00ff) |
          (((a & 0x00ff00) * (256 - w) + (b & 0x00ff00) * sw) >> 8 & 0x00ff00);
      }
    }
    if (clip_color_mask && ppu->overworldBackdrop && PPU_mode(ppu) == 1 && ppu->bgXsc[2] == 0x53)
      PpuDrawOverworldBackdrop(ppu, span_start, span_left, span_right, y);
  } while (cw_clip_math >>= 1, ++windex < cwin.nr);
}

static uint32_t PpuHudColor(const Ppu *ppu, int index) {
  uint16_t c = ppu->cgram[index];
  // Alpha marks a drawn pixel; the frame copy drops it.
  return 0xff000000 | ppu->brightnessMult[c & 31] << 16 |
         ppu->brightnessMult[(c >> 5) & 31] << 8 | ppu->brightnessMult[(c >> 10) & 31];
}

static bool ppu_evaluateSprites(Ppu* ppu, int line, bool wide, int candle_offset) {
  static const uint8 spriteSizes[8][2] = {
    {8, 16}, {8, 32}, {8, 64}, {16, 32},
    {16, 64}, {32, 64}, {16, 32}, {16, 32}
  };

  // TODO: iterate over oam normally to determine in-range sprites,
  //   then iterate those in-range sprites in reverse for tile-fetching
  // TODO: rectangular sprites, wierdness with sprites at -256
  // The castle flame cluster uses OAM entries 124 through 127.
  uint8_t index = candle_offset ? 124 * 2 : PPU_objPriority(ppu) ? (ppu->oamaddl & 0xfe) : 0;
  int count = candle_offset ? 4 : 128;
  int spritesFound = 0;
  int tilesFound = 0;
  for (int i = 0; i < count; i++) {
    int y = ppu->oam[index] >> 8;
    // Use the signed position on native rows too, or a distant tile wraps
    // into the middle of the picture. A recorded Y of 240 is a real tile.
    int wideY = ppu->wideSpriteY[index >> 1];
    int row;
    if (wideY != INT16_MAX && (uint8)wideY == y) {
      row = line - wideY;
    } else if (ppu->extendedWorldRow) {
      if (y == 0xf0) {  // Unused native OAM entry.
        index += 2;
        continue;
      }
      row = line - (y > 0xf0 ? y - 256 : y);
    } else {
      row = (uint8)(line - y);
    }
    int oamFlags = (ppu->highOam[index >> 3] >> (index & 7)) & 3;
    int spriteSize = spriteSizes[PPU_objSize(ppu)][oamFlags >> 1];
    int spriteHeight = PPU_objInterlace(ppu) ? spriteSize / 2 : spriteSize;
    if (row >= 0 && row < spriteHeight) {
      // in y-range, get the x location, using the high bit as well
      int rawX = ppu->oam[index] & 0xff;
      int x = rawX - (oamFlags & 1) * 256;
      if (candle_offset) {
        x = rawX + candle_offset;
      } else if (ppu->extraLeftRight) {
        int wideX = ppu->wideSpriteX[index >> 1];
        // Resolve the position before either pass clips it. A distant sprite can otherwise
        // wrap into the classic viewport and appear as a sliver at its edge.
        // A hardware slot may have been reused since the extended position was recorded.
        bool matchesSlot = (uint8)wideX == rawX && ((unsigned)wideX >= kPpuXPixels) == (bool)(oamFlags & 1);
        if (wideX != INT16_MAX && matchesSlot) {
          x = wideX;
        } else if (wide && x == -128 && oamFlags == 1) {
          // Native sprite code uses this position and size flag to hide individual tiles.
          index += 2;
          continue;
        }
      }
      int extra = ppu->extraLeftRight;
      int left = wide ? -(candle_offset ? extra : IntMin(extra, ppu->wideLeft[4])) : 0;
      int right = kPpuXPixels + (wide ? (candle_offset ? extra : IntMin(extra, ppu->wideRight[4])) : 0);
      bool in_range = wide ? ((x < 0 && x + spriteSize > left) ||
                     (x + spriteSize > kPpuXPixels && x < right)) : x > -spriteSize && x < right;
      if (in_range) {
        // break if we found 32 sprites already
        spritesFound++;
        if(!wide && spritesFound > 32) {
          ppu->rangeOver = true;
          break;
        }
        // update row according to obj-interlace
        if(PPU_objInterlace(ppu)) row = row * 2 + (ppu->evenFrame ? 0 : 1);
        // get some data for the sprite and y-flip row if needed
        int oam1 = ppu->oam[index + 1];
        int slot = index >> 1;
        const uint16 *bank = ppu->spriteBank[slot].attributes == oam1 ? ppu->spriteBank[slot].tiles : NULL;
        const uint16 *colors = bank ? ppu->spriteBank[slot].palette : NULL;
        int tile = oam1 & 0xff;
        int objAdr = (oam1 & 0x100) ? PPU_objTileAdr2(ppu) : PPU_objTileAdr1(ppu);
        int palette = (oam1 & 0xe00) >> 9;
        bool hFlipped = oam1 & 0x4000;
        if(oam1 & 0x8000) row = spriteSize - 1 - row;
        // fetch all tiles in x-range
        int paletteBase = 0x80 + 16 * ((oam1 & 0xe00) >> 9);
        int prio = SPRITE_PRIO_TO_PRIO((oam1 & 0x3000) >> 12, (oam1 & 0x800) == 0);
        PpuZbufType z = paletteBase + (prio << 8);

        for(int col = 0; col < spriteSize; col += 8) {
          int tile_x = col + x;
          if (tile_x + 8 > left && tile_x < right &&
              (!wide || tile_x < 0 || tile_x + 8 > 256)) {
            // break if we found 34 8*1 slivers already
            tilesFound++;
            if(!wide && tilesFound > 34) {
              ppu->timeOver = true;
              break;
            }
            // figure out which tile this uses, looping within 16x16 pages, and get it's data
            int usedCol = oam1 & 0x4000 ? spriteSize - 1 - col : col;
            int usedTile = ((((oam1 & 0xff) >> 4) + (row >> 3)) << 4) | (((oam1 & 0xf) + (usedCol >> 3)) & 0xf);
            const uint16 *addr = bank ? bank + (usedTile & 127) * 16 + (row & 7)
                                      : &ppu->vram[(objAdr + usedTile * 16 + (row & 7)) & 0x7fff];
            uint32 plane = addr[0] | addr[8] << 16;
            // go over each pixel
            int px_left = IntMax(left - tile_x, 0);
            int px_right = IntMin(right - tile_x, 8);
            if (wide) {
              // Extra sprites use only side pixels. The original sprite budget and screen stay intact.
              if (tile_x < 0)
                px_right = IntMin(px_right, -tile_x);
              else
                px_left = IntMax(px_left, 256 - tile_x);
            }
            if (ppu->hudCapture && index == ppu->hudSpriteIndex && !ppu->extendedWorldRow &&
                line < kPpuHudLines) {
              uint32_t *hud = ppu->hudCapture + line * kPpuXPixels;
              for (int px = px_left; px < px_right; px++) {
                int shift = oam1 & 0x4000 ? px : 7 - px;
                uint32 bits = plane >> shift;
                int pixel = (bits >> 0) & 1 | (bits >> 7) & 2 | (bits >> 14) & 4 | (bits >> 21) & 8;
                if (pixel && tile_x + px >= 0 && tile_x + px < kPpuXPixels)
                  hud[tile_x + px] = PpuHudColor(ppu, paletteBase + pixel);
              }
              continue;
            }
            PpuZbufType *dst = ppu->objBuffer.data + tile_x + px_left + kPpuExtraLeftRight;

            for (int px = px_left; px < px_right; px++, dst++) {
              int shift = oam1 & 0x4000 ? px : 7 - px;
              uint32 bits = plane >> shift;
              int pixel = (bits >> 0) & 1 | (bits >> 7) & 2 | (bits >> 14) & 4 | (bits >> 21) & 8;
              // draw it in the buffer if there is a pixel here, and the buffer there is still empty
              if (pixel != 0 && (dst[0] & 0xff) == 0) {
                if (colors && pixel >= 2 && pixel <= 7) {
                  ppu->spriteColor[tile_x + px + kPpuExtraLeftRight] = colors[pixel - 2];
                  dst[0] = (prio << 8) | 0x80;
                } else {
                  dst[0] = z + pixel;
                }
              }
            }

          }
        }
        if(!wide && tilesFound > 34) break; // break out of sprite-loop if max tiles found
      }
    }
    index += 2;
  }
  return tilesFound != 0;
}

static uint16_t ppu_getVramRemap(Ppu* ppu) {
  uint16_t adr = ppu->vramPointer;
  switch(ppu->vramRemapMode) {
    case 0: return adr;
    case 1: return (adr & 0xff00) | ((adr & 0xe0) >> 5) | ((adr & 0x1f) << 3);
    case 2: return (adr & 0xfe00) | ((adr & 0x1c0) >> 6) | ((adr & 0x3f) << 3);
    case 3: return (adr & 0xfc00) | ((adr & 0x380) >> 7) | ((adr & 0x7f) << 3);
  }
  return adr;
}

uint8_t ppu_read(Ppu* ppu, uint8_t adr) {
  switch(adr) {
  case 0x34:
  case 0x35:
  case 0x36: {
    int result = ppu->m7matrix[0] * (ppu->m7matrix[1] >> 8);
    return (result >> (8 * (adr - 0x34))) & 0xff;
  }
    case 0x37: {
      //assert(0);
      return 0;
    }
    case 0x38: {
      uint8_t ret = 0;
      if(ppu->oamInHigh) {
        ret = ppu->highOam[((ppu->oamAdr & 0xf) << 1) | ppu->oamSecondWrite];
        if(ppu->oamSecondWrite) {
          ppu->oamAdr++;
          if(ppu->oamAdr == 0) ppu->oamInHigh = false;
        }
      } else {
        if(!ppu->oamSecondWrite) {
          ret = ppu->oam[ppu->oamAdr] & 0xff;
        } else {
          ret = ppu->oam[ppu->oamAdr++] >> 8;
          if(ppu->oamAdr == 0) ppu->oamInHigh = true;
        }
      }
      ppu->oamSecondWrite = !ppu->oamSecondWrite;
      return ret;
    }
    case 0x39: {
      uint16_t val = ppu->vramReadBuffer;
      if(!ppu->vramIncrementOnHigh) {
        ppu->vramReadBuffer = ppu->vram[ppu_getVramRemap(ppu) & 0x7fff];
        ppu->vramPointer += ppu->vramIncrement;
      }
      return val & 0xff;
    }
    case 0x3a: {
      uint16_t val = ppu->vramReadBuffer;
      if(ppu->vramIncrementOnHigh) {
        ppu->vramReadBuffer = ppu->vram[ppu_getVramRemap(ppu) & 0x7fff];
        ppu->vramPointer += ppu->vramIncrement;
      }
      return val >> 8;
    }
    case 0x3b: {
      uint8_t ret = 0;
      if(!ppu->cgramSecondWrite) {
        ret = ppu->cgram[ppu->cgramPointer] & 0xff;
      } else {
        ret = ((ppu->cgram[ppu->cgramPointer++] >> 8) & 0x7f);
      }
      ppu->cgramSecondWrite = !ppu->cgramSecondWrite;
      return ret;
    }
    case 0x3c: {
      uint8_t val = 0;
      if(ppu->hCountSecond) {
        val = ((ppu->hCount >> 8) & 1);
      } else {
        val = ppu->hCount & 0xff;
      }
      ppu->hCountSecond = !ppu->hCountSecond;
      return val;
    }
    case 0x3d: {
      uint8_t val = 0;
      if(ppu->vCountSecond) {
        val = ((ppu->vCount >> 8) & 1);
      } else {
        val = ppu->vCount & 0xff;
      }
      ppu->vCountSecond = !ppu->vCountSecond;
      return val;
    }
    case 0x3e: {
      uint8_t val = 0x1; // ppu1 version (4 bit)
      val |= ppu->rangeOver << 6;
      val |= ppu->timeOver << 7;
      return val;
    }
    case 0x3f: {
      uint8_t val = 0x3; // ppu2 version (4 bit), bit 4: ntsc/pal
      val |= ppu->countersLatched << 6;
      val |= ppu->evenFrame << 7;
      ppu->countersLatched = false; // TODO: only when ppulatch is set
      ppu->hCountSecond = false;
      ppu->vCountSecond = false;
      return val;
    }
    default: {
      assert(0);
      return 0;
    }
  }
}

void ppu_write(Ppu* ppu, uint8_t adr, uint8_t val) {
//  if (adr != 24 && adr != 25)
//    printf("ppu_write(%d, %d)\n", adr, val);
  switch(adr) {
    case INIDISP & 0xff:
      ppu->inidisp = val;
      break;
    case OBSEL & 0xff:
      ppu->obsel = val;
      break;
    case OAMADDL & 0xff:
      ppu->oamaddl = val;
      ppu->oamAdr = val;
      ppu->oamInHigh = ppu->oamaddh & 1;
      ppu->oamSecondWrite = false;
      break;
    case OAMADDH & 0xff:
      ppu->oamaddh = val;
      ppu->oamInHigh = val & 1;
      ppu->oamAdr = ppu->oamaddl;
      ppu->oamSecondWrite = false;
      break;
    case 0x04: {
      if(ppu->oamInHigh) {
        ppu->highOam[((ppu->oamAdr & 0xf) << 1) | ppu->oamSecondWrite] = val;
        if(ppu->oamSecondWrite) {
          ppu->oamAdr++;
          if(ppu->oamAdr == 0) ppu->oamInHigh = false;
        }
      } else {
        if(!ppu->oamSecondWrite) {
          ppu->oamBuffer = val;
        } else {
          ppu->oam[ppu->oamAdr++] = (val << 8) | ppu->oamBuffer;
          if(ppu->oamAdr == 0) ppu->oamInHigh = true;
        }
      }
      ppu->oamSecondWrite = !ppu->oamSecondWrite;
      break;
    }
    case BGMODE & 0xff:
      assert((val & 0xf0) == 0);
      ppu->bgmode = val;
      break;
    case MOSAIC & 0xff:
      ppu->mosaic = val;
      ppu->mosaicStartLine = 0;// ppu->snes->vPos;
      break;
    case BG1SC & 0xff:
    case BG2SC & 0xff:
    case BG3SC & 0xff:
    case BG4SC & 0xff:
      ppu->bgXsc[adr - 7] = val;
      break;
    case BG12NBA & 0xff:
      ppu->bgTileAdr = ppu->bgTileAdr & 0xff00 | val;
      break;
    case BG34NBA & 0xff:
      ppu->bgTileAdr = ppu->bgTileAdr & 0xff | val << 8;
      break;
    case 0x0d: {
      ppu->m7matrix[6] = ((val << 8) | ppu->m7prev) & 0x1fff;
      ppu->m7prev = val;
      // fallthrough to normal layer BG-HOFS
    }
    case 0x0f:
    case 0x11:
    case 0x13: {
      ppu->hScroll[(adr - 0xd) / 2] = ((val << 8) | (ppu->scrollPrev & 0xf8) | (ppu->scrollPrev2 & 0x7)) & 0x3ff;
      ppu->scrollPrev = val;
      ppu->scrollPrev2 = val;
      break;
    }
    case 0x0e: {
      ppu->m7matrix[7] = ((val << 8) | ppu->m7prev) & 0x1fff;
      ppu->m7prev = val;
      // fallthrough to normal layer BG-VOFS
    }
    case 0x10:
    case 0x12:
    case 0x14: {
      ppu->vScroll[(adr - 0xe) / 2] = ((val << 8) | ppu->scrollPrev) & 0x3ff;
      ppu->scrollPrev = val;
      break;
    }
    case 0x15: {
      if((val & 3) == 0) {
        ppu->vramIncrement = 1;
      } else if((val & 3) == 1) {
        ppu->vramIncrement = 32;
      } else {
        ppu->vramIncrement = 128;
      }
      ppu->vramRemapMode = (val & 0xc) >> 2;
      ppu->vramIncrementOnHigh = val & 0x80;
      break;
    }
    case 0x16: {
      ppu->vramPointer = (ppu->vramPointer & 0xff00) | val;
      ppu->vramReadBuffer = ppu->vram[ppu_getVramRemap(ppu) & 0x7fff];
      break;
    }
    case 0x17: {
      ppu->vramPointer = (ppu->vramPointer & 0x00ff) | (val << 8);
      ppu->vramReadBuffer = ppu->vram[ppu_getVramRemap(ppu) & 0x7fff];
      break;
    }
    case 0x18: {
      // TODO: vram access during rendering (also cgram and oam)
      uint16_t vramAdr = ppu_getVramRemap(ppu);
      ppu->vram[vramAdr & 0x7fff] = (ppu->vram[vramAdr & 0x7fff] & 0xff00) | val;
      if(!ppu->vramIncrementOnHigh) ppu->vramPointer += ppu->vramIncrement;
      break;
    }
    case 0x19: {
      uint16_t vramAdr = ppu_getVramRemap(ppu);
      ppu->vram[vramAdr & 0x7fff] = (ppu->vram[vramAdr & 0x7fff] & 0x00ff) | (val << 8);
      if(ppu->vramIncrementOnHigh) ppu->vramPointer += ppu->vramIncrement;
      break;
    }
    case M7SEL & 0xff:
      ppu->m7sel = val;
      break;
    case 0x1b:
    case 0x1c:
    case 0x1d:
    case 0x1e:
      ppu->m7matrix[adr - 0x1b] = (val << 8) | ppu->m7prev;
      ppu->m7prev = val;
      break;
    case 0x1f:
    case 0x20:
      ppu->m7matrix[adr - 0x1b] = ((val << 8) | ppu->m7prev) & 0x1fff;
      ppu->m7prev = val;
      break;
    case 0x21:
      ppu->cgramPointer = val;
      ppu->cgramSecondWrite = false;
      break;
    case 0x22:
      if(!ppu->cgramSecondWrite) {
        ppu->cgramBuffer = val;
      } else {
        ppu->cgram[ppu->cgramPointer++] = (val << 8) | ppu->cgramBuffer;
      }
      ppu->cgramSecondWrite = !ppu->cgramSecondWrite;
      break;
    case 0x23:
      ppu->windowsel = (ppu->windowsel & ~0xff) | val;
      break;
    case 0x24:
      ppu->windowsel = (ppu->windowsel & ~0xff00) | (val << 8);
      break;
    case 0x25:
      ppu->windowsel = (ppu->windowsel & ~0xff0000) | (val << 16);
      break;
    case 0x26:
      ppu->window1left = val;
      break;
    case 0x27:
      ppu->window1right = val;
      break;
    case 0x28:
      ppu->window2left = val;
      break;
    case 0x29:
      ppu->window2right = val;
      break;
    case WBGLOG & 0xff:
      ppu->wbgobjlog = ppu->wbgobjlog & 0xff00 | val;
      break;
    case WOBJLOG & 0xff:
      ppu->wbgobjlog = ppu->wbgobjlog & 0xff | val << 8;
      break;
    case TM & 0xff:
      ppu->screenEnabled[0] = val;
      break;
    case TS & 0xff:
      ppu->screenEnabled[1] = val;
      break;
    case TMW & 0xff:
      ppu->screenWindowed[0] = val;
      break;
    case TSW & 0xff:
      ppu->screenWindowed[1] = val;
      break;
    case CGWSEL & 0xff:
      ppu->cgwsel = val;
      break;
    case CGADSUB & 0xff:
      ppu->cgadsub = val;
      break;
    case COLDATA & 0xff:
      if (val & 0x80) ppu->fixedColor = (ppu->fixedColor & ~(0x1f << 10)) | (val & 0x1f) << 10; // blue
      if (val & 0x40) ppu->fixedColor = (ppu->fixedColor & ~(0x1f <<  5)) | (val & 0x1f) << 5;  // green
      if (val & 0x20) ppu->fixedColor = (ppu->fixedColor & ~(0x1f <<  0)) | (val & 0x1f) << 0;  // red
      break;
    case SETINI & 0xff:
      ppu->setini = val;
      break;
    default:
      break;
  }
}

int PpuGetCurrentRenderScale(Ppu *ppu, uint32_t render_flags) {
  return 1;
}
