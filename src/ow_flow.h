#ifndef OW_FLOW_H
#define OW_FLOW_H

// Water that flows into what is opened beside it (ticket 226). Pure: the world is reached through callbacks. Water isn't
// used up, and never gets above the top of the water it came from. Coordinates are world tiles; rows count downwards.
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "ow_world.h"  // kOwTorch.

enum { kFlowQueue = 2048, kFlowOpenings = 8, kFlowMost = 1500, kFlowSaveBytes = 2 + 7 * kFlowOpenings + 7 * kFlowQueue };

typedef struct OwFlowCell { int32_t x; int16_t y; uint8_t opening, pad; } OwFlowCell;
// level: the top row that fills. left: cells it may still fill. queued: its cells still to spread from.
typedef struct OwFlowOpening { int16_t level; uint16_t left, queued; uint8_t used, pad; } OwFlowOpening;
typedef struct OwFlow {
	OwFlowCell cell[kFlowQueue];  // A ring.
	OwFlowOpening opening[kFlowOpenings];
	uint16_t head, count;
} OwFlow;

typedef struct OwFlowWorld {
	int (*tile)(int x, int y);    // Material id (ow_gen2.h).
	bool (*fill)(int x, int y);   // Puts water there, over what OwFlowEmpty allows. False: it couldn't.
	void (*harden)(int x, int y);  // Lava the water reached turns to stone (ticket 228).
} OwFlowWorld;

// What water takes the place of: air, and the loose things that pop off.
static inline int OwFlowEmpty(int t) {
	return t == kMatAir || OwFoliage(t) || t == kMatCoin || t == kOwTorch;
}

// Call after the block at (x, y) has gone.
void OwFlowOpen(OwFlow *f, const OwFlowWorld *w, int x, int y);
// Spreads from one cell.
void OwFlowStep(OwFlow *f, const OwFlowWorld *w);
// The world file: only what is queued. Put gives its size (at most kFlowSaveBytes); Get the bytes it read, 0 if bad.
size_t OwFlowPut(uint8_t *out, const OwFlow *f);
size_t OwFlowGet(OwFlow *f, const uint8_t *in, size_t n);

#endif
